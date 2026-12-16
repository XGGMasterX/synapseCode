#include "synapse/core/ax/BuiltInAgentTools.hpp"
#include "synapse/core/editor/Document.hpp"
#include "synapse/core/platform/PlatformUtils.hpp"
#include "synapse/core/project/ProjectScaffolderService.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace synapse::core::ax {

namespace {

std::filesystem::path resolveWorkspacePath(
    const project::WorkspaceService& workspace,
    const std::string& rawPath) {
    std::filesystem::path candidate(rawPath);
    if (candidate.is_absolute() || workspace.rootPath().empty()) {
        return candidate;
    }
    return workspace.rootPath() / candidate;
}

nlohmann::json fileEntryToJson(const filesystem::FileEntry& entry, const std::filesystem::path& root) {
    std::error_code ec;
    const auto rel = std::filesystem::relative(entry.path, root, ec);
    nlohmann::json node{
        {"name", entry.name},
        {"path", ec ? entry.path.generic_string() : rel.generic_string()},
        {"type", entry.isDirectory ? "directory" : "file"},
    };
    if (!entry.isDirectory) {
        node["sizeBytes"] = entry.sizeBytes;
    } else {
        nlohmann::json children = nlohmann::json::array();
        for (const auto& child : entry.children) {
            children.push_back(fileEntryToJson(child, root));
        }
        node["children"] = std::move(children);
    }
    return node;
}

class ProjectInspectTool final : public IAgentTool {
public:
    explicit ProjectInspectTool(project::WorkspaceService& workspace)
        : workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.inspect",
            "project",
            "Analyze C++/CMake and Java/Kotlin/Gradle project metadata and active configuration",
            {
                {"type", "object"},
                {"properties", {
                    {"path", {{"type", "string"}, {"description", "Optional workspace root path"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        const std::string targetPath =
            (args.contains("path") && args["path"].is_string()) ? args["path"].get<std::string>() : "";
        const std::string projRoot =
            (args.contains("projectRoot") && args["projectRoot"].is_string()) ? args["projectRoot"].get<std::string>() : "";
        if (!targetPath.empty()) {
            if (!workspace_.openWorkspace(targetPath, projRoot)) {
                return AgentResult::failure("Unable to open workspace: " + targetPath);
            }
        } else if (!projRoot.empty()) {
            if (!workspace_.setProjectRoot(projRoot)) {
                return AgentResult::failure("Unable to set projectRoot: " + projRoot);
            }
        } else if (!workspace_.rootPath().empty()) {
            workspace_.refresh();
        }
        if (workspace_.rootPath().empty()) {
            return AgentResult::failure("No active workspace");
        }
        nlohmann::json discovered = nlohmann::json::array();
        for (const auto& p : workspace_.discoveredProjectRoots()) {
            discovered.push_back(p.generic_string());
        }
        return AgentResult::success({
            {"workspaceRoot", workspace_.rootPath().generic_string()},
            {"projectRoot", workspace_.projectRoot().generic_string()},
            {"discoveredProjectRoots", discovered},
            {"project", workspace_.metadata().toJson()},
            {"config", workspace_.config().toJson()},
        });
    }

private:
    project::WorkspaceService& workspace_;
};

class ProjectTreeTool final : public IAgentTool {
public:
    ProjectTreeTool(
        const filesystem::IFileSystem& fileSystem,
        project::WorkspaceService& workspace)
        : fileSystem_(fileSystem), workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.tree",
            "project",
            "Return the directory tree of the active workspace",
            {
                {"type", "object"},
                {"properties", {
                    {"path", {{"type", "string"}}},
                    {"maxDepth", {{"type", "integer"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        std::filesystem::path root = workspace_.rootPath();
        if (args.contains("path") && args["path"].is_string() && !args["path"].get<std::string>().empty()) {
            root = args["path"].get<std::string>();
        }
        if (root.empty() || !fileSystem_.isDirectory(root)) {
            return AgentResult::failure("Invalid workspace directory");
        }
        std::size_t maxDepth = 6;
        if (args.contains("maxDepth") && args["maxDepth"].is_number_integer()) {
            maxDepth = static_cast<std::size_t>(std::clamp(args["maxDepth"].get<int>(), 1, 16));
        }
        const auto tree = fileSystem_.listTree(root, maxDepth);
        return AgentResult::success(fileEntryToJson(tree, root));
    }

private:
    const filesystem::IFileSystem& fileSystem_;
    project::WorkspaceService& workspace_;
};

class ConfigGetTool final : public IAgentTool {
public:
    explicit ConfigGetTool(project::WorkspaceService& workspace)
        : workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.config.get",
            "config",
            "Read all workspace/editor configuration or a single key",
            {
                {"type", "object"},
                {"properties", {
                    {"key", {{"type", "string"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (args.contains("key") && args["key"].is_string() && !args["key"].get<std::string>().empty()) {
            const std::string key = args["key"].get<std::string>();
            const auto value = workspace_.config().getValue(key);
            if (!value.has_value()) {
                return AgentResult::failure("Unknown configuration key: " + key);
            }
            return AgentResult::success({{"key", key}, {"value", *value}});
        }
        return AgentResult::success(workspace_.config().toJson());
    }

private:
    project::WorkspaceService& workspace_;
};

class ConfigSetTool final : public IAgentTool {
public:
    explicit ConfigSetTool(project::WorkspaceService& workspace)
        : workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.config.set",
            "config",
            "Update and persist a workspace/editor configuration key",
            {
                {"type", "object"},
                {"required", {"key", "value"}},
                {"properties", {
                    {"key", {{"type", "string"}}},
                    {"value", {{"description", "New configuration value"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (!args.contains("key") || !args["key"].is_string() || !args.contains("value")) {
            return AgentResult::failure("Parameters 'key' and 'value' are required");
        }
        const std::string key = args["key"].get<std::string>();
        if (!workspace_.updateConfig(key, args["value"])) {
            return AgentResult::failure("Invalid configuration key or value type: " + key);
        }
        return AgentResult::success({
            {"key", key},
            {"value", args["value"]},
            {"config", workspace_.config().toJson()},
        });
    }

private:
    project::WorkspaceService& workspace_;
};

class CodeReadTool final : public IAgentTool {
public:
    CodeReadTool(
        const filesystem::IFileSystem& fileSystem,
        project::WorkspaceService& workspace)
        : fileSystem_(fileSystem), workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "code.read",
            "code",
            "Read a source or build file with optional line range",
            {
                {"type", "object"},
                {"required", {"path"}},
                {"properties", {
                    {"path", {{"type", "string"}}},
                    {"startLine", {{"type", "integer"}}},
                    {"endLine", {{"type", "integer"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (!args.contains("path") || !args["path"].is_string()) {
            return AgentResult::failure("Parameter 'path' is required");
        }
        const auto resolved = resolveWorkspacePath(workspace_, args["path"].get<std::string>());
        const auto text = fileSystem_.readText(resolved);
        if (!text.has_value()) {
            return AgentResult::failure("Unable to read file: " + resolved.string());
        }

        editor::Document doc(resolved, *text);
        std::string output = doc.content();
        std::size_t startLine = 1;
        std::size_t endLine = doc.lineCount();
        if (args.contains("startLine") && args["startLine"].is_number_integer()) {
            startLine = static_cast<std::size_t>(std::max(1, args["startLine"].get<int>()));
            endLine = args.contains("endLine") && args["endLine"].is_number_integer()
                          ? static_cast<std::size_t>(std::max(1, args["endLine"].get<int>()))
                          : doc.lineCount();
            output = doc.readLineRange(startLine, endLine);
        }

        return AgentResult::success({
            {"path", resolved.generic_string()},
            {"language", doc.languageId()},
            {"lineCount", doc.lineCount()},
            {"startLine", startLine},
            {"endLine", std::min(endLine, doc.lineCount())},
            {"content", output},
        });
    }

private:
    const filesystem::IFileSystem& fileSystem_;
    project::WorkspaceService& workspace_;
};

class CodeWriteTool final : public IAgentTool {
public:
    CodeWriteTool(
        const filesystem::IFileSystem& fileSystem,
        project::WorkspaceService& workspace,
        editor::EditorService* editorService,
        diff::AgentChangeReviewService* reviewService)
        : fileSystem_(fileSystem),
          workspace_(workspace),
          editorService_(editorService),
          reviewService_(reviewService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "code.write",
            "code",
            "Write or stage a source or configuration file change",
            {
                {"type", "object"},
                {"required", {"path", "content"}},
                {"properties", {
                    {"path", {{"type", "string"}}},
                    {"content", {{"type", "string"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (!args.contains("path") || !args["path"].is_string() ||
            !args.contains("content") || !args["content"].is_string()) {
            return AgentResult::failure("Parameters 'path' and 'content' are required");
        }
        const auto resolved = resolveWorkspacePath(workspace_, args["path"].get<std::string>());
        const std::string content = args["content"].get<std::string>();
        const std::string baseContent = fileSystem_.readText(resolved).value_or("");

        if (reviewService_ != nullptr && fileSystem_.exists(resolved)) {
            reviewService_->stageAgentChange(resolved, baseContent, content, "code.write");
            if (editorService_ != nullptr) {
                editorService_->openFile(resolved);
            }
            return AgentResult::success({
                {"path", resolved.generic_string()},
                {"stagedForReview", true},
            });
        }

        if (!fileSystem_.writeText(resolved, content)) {
            return AgentResult::failure("Failed to write file: " + resolved.string());
        }
        if (reviewService_ != nullptr) {
            reviewService_->stageAgentChange(resolved, "", content, "code.write");
        }
        if (editorService_ != nullptr) {
            editorService_->reloadFile(resolved);
        }
        workspace_.refresh();
        return AgentResult::success({
            {"path", resolved.generic_string()},
            {"bytesWritten", content.size()},
            {"stagedForReview", reviewService_ != nullptr},
        });
    }

private:
    const filesystem::IFileSystem& fileSystem_;
    project::WorkspaceService& workspace_;
    editor::EditorService* editorService_{nullptr};
    diff::AgentChangeReviewService* reviewService_{nullptr};
};

class CodePatchTool final : public IAgentTool {
public:
    CodePatchTool(
        const filesystem::IFileSystem& fileSystem,
        project::WorkspaceService& workspace,
        editor::EditorService* editorService,
        diff::AgentChangeReviewService* reviewService)
        : fileSystem_(fileSystem),
          workspace_(workspace),
          editorService_(editorService),
          reviewService_(reviewService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "code.patch",
            "code",
            "Apply or stage a targeted text replacement inside an existing file",
            {
                {"type", "object"},
                {"required", {"path", "oldText", "newText"}},
                {"properties", {
                    {"path", {{"type", "string"}}},
                    {"oldText", {{"type", "string"}}},
                    {"newText", {{"type", "string"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (!args.contains("path") || !args["path"].is_string() ||
            !args.contains("oldText") || !args["oldText"].is_string() ||
            !args.contains("newText") || !args["newText"].is_string()) {
            return AgentResult::failure("Parameters 'path', 'oldText', and 'newText' are required");
        }

        const auto resolved = resolveWorkspacePath(workspace_, args["path"].get<std::string>());
        const std::string oldText = args["oldText"].get<std::string>();
        const std::string newText = args["newText"].get<std::string>();

        if (reviewService_ != nullptr) {
            std::string sourceContent;
            if (const auto* pending = reviewService_->getReview(resolved); pending != nullptr) {
                sourceContent = pending->proposedContent;
            } else {
                const auto diskText = fileSystem_.readText(resolved);
                if (!diskText.has_value()) {
                    return AgentResult::failure("Unable to read file: " + resolved.string());
                }
                sourceContent = *diskText;
            }
            const std::size_t pos = sourceContent.find(oldText);
            if (pos == std::string::npos) {
                return AgentResult::failure("Target text not found in file: " + resolved.string());
            }
            std::string updated = sourceContent;
            updated.replace(pos, oldText.size(), newText);
            reviewService_->stageAgentChange(resolved, sourceContent, updated, "code.patch");
            if (editorService_ != nullptr) {
                editorService_->openFile(resolved);
            }
            return AgentResult::success({
                {"path", resolved.generic_string()},
                {"stagedForReview", true},
            });
        }

        if (editorService_ != nullptr) {
            if (!editorService_->patchFile(resolved, oldText, newText)) {
                return AgentResult::failure("Target text not found or unable to patch: " + resolved.string());
            }
        } else {
            const auto current = fileSystem_.readText(resolved);
            if (!current.has_value()) {
                return AgentResult::failure("Unable to read file: " + resolved.string());
            }
            const std::size_t pos = current->find(oldText);
            if (pos == std::string::npos) {
                return AgentResult::failure("Target text not found in file: " + resolved.string());
            }
            std::string updated = *current;
            updated.replace(pos, oldText.size(), newText);
            if (!fileSystem_.writeText(resolved, updated)) {
                return AgentResult::failure("Failed to write patched file: " + resolved.string());
            }
        }

        return AgentResult::success({
            {"path", resolved.generic_string()},
            {"patched", true},
        });
    }

private:
    const filesystem::IFileSystem& fileSystem_;
    project::WorkspaceService& workspace_;
    editor::EditorService* editorService_{nullptr};
    diff::AgentChangeReviewService* reviewService_{nullptr};
};

class CodeSearchTool final : public IAgentTool {
public:
    CodeSearchTool(
        const filesystem::IFileSystem& fileSystem,
        project::WorkspaceService& workspace)
        : fileSystem_(fileSystem), workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "code.search",
            "code",
            "Search for a substring across workspace files",
            {
                {"type", "object"},
                {"required", {"query"}},
                {"properties", {
                    {"query", {{"type", "string"}}},
                    {"subpath", {{"type", "string"}}},
                    {"maxResults", {{"type", "integer"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (!args.contains("query") || !args["query"].is_string() || args["query"].get<std::string>().empty()) {
            return AgentResult::failure("Parameter 'query' is required");
        }
        if (workspace_.rootPath().empty()) {
            return AgentResult::failure("No active workspace");
        }

        const std::string query = args["query"].get<std::string>();
        const std::size_t maxResults =
            args.contains("maxResults") && args["maxResults"].is_number_integer()
                ? static_cast<std::size_t>(std::clamp(args["maxResults"].get<int>(), 1, 500))
                : 50;

        std::filesystem::path searchRoot = workspace_.rootPath();
        if (args.contains("subpath") && args["subpath"].is_string() && !args["subpath"].get<std::string>().empty()) {
            searchRoot = resolveWorkspacePath(workspace_, args["subpath"].get<std::string>());
        }

        nlohmann::json matches = nlohmann::json::array();
        std::size_t totalMatches = 0;
        std::vector<std::filesystem::path> files;
        if (fileSystem_.isRegularFile(searchRoot)) {
            files.push_back(searchRoot);
        } else {
            files = fileSystem_.listFilesRecursive(searchRoot, 8);
        }
        for (const auto& file : files) {
            const auto content = fileSystem_.readText(file);
            if (!content.has_value()) {
                continue;
            }
            std::istringstream stream(*content);
            std::string line;
            std::size_t lineNumber = 0;
            while (std::getline(stream, line)) {
                ++lineNumber;
                if (line.find(query) != std::string::npos) {
                    ++totalMatches;
                    if (matches.size() < maxResults) {
                        std::error_code ec;
                        const auto rel = std::filesystem::relative(file, workspace_.rootPath(), ec);
                        matches.push_back({
                            {"file", ec ? file.generic_string() : rel.generic_string()},
                            {"line", lineNumber},
                            {"preview", line.substr(0, 160)},
                        });
                    }
                }
            }
        }

        return AgentResult::success({
            {"query", query},
            {"count", matches.size()},
            {"totalMatches", totalMatches},
            {"matches", matches},
        });
    }

private:
    const filesystem::IFileSystem& fileSystem_;
    project::WorkspaceService& workspace_;
};

class GitStatusTool final : public IAgentTool {
public:
    GitStatusTool(project::WorkspaceService& workspace, git::IGitService& gitService)
        : workspace_(workspace), gitService_(gitService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "git.status",
            "git",
            "Return Git repository status, branch, and changed files",
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    AgentResult execute(const nlohmann::json&) override {
        if (workspace_.rootPath().empty()) {
            return AgentResult::failure("No active workspace");
        }
        return AgentResult::success(gitService_.refresh(workspace_.rootPath()).toJson());
    }

private:
    project::WorkspaceService& workspace_;
    git::IGitService& gitService_;
};

class GitDiffTool final : public IAgentTool {
public:
    GitDiffTool(project::WorkspaceService& workspace, git::IGitService& gitService)
        : workspace_(workspace), gitService_(gitService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "git.diff",
            "git",
            "Return Git unified diff for a file path",
            {
                {"type", "object"},
                {"required", {"path"}},
                {"properties", {
                    {"path", {{"type", "string"}}},
                    {"staged", {{"type", "boolean"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (!args.contains("path") || !args["path"].is_string()) {
            return AgentResult::failure("Parameter 'path' is required");
        }
        const bool staged = args.value("staged", false);
        const std::string diffText = gitService_.fileDiff(
            workspace_.rootPath(),
            args["path"].get<std::string>(),
            staged);
        return AgentResult::success({{"path", args["path"]}, {"staged", staged}, {"diff", diffText}});
    }

private:
    project::WorkspaceService& workspace_;
    git::IGitService& gitService_;
};

class GitBranchesTool final : public IAgentTool {
public:
    GitBranchesTool(project::WorkspaceService& workspace, git::IGitService& gitService)
        : workspace_(workspace), gitService_(gitService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "git.branches",
            "git",
            "List local Git branches and upstream tracking",
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    AgentResult execute(const nlohmann::json&) override {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& b : gitService_.listBranches(workspace_.rootPath())) {
            arr.push_back({
                {"name", b.name},
                {"current", b.isCurrent},
                {"upstream", b.upstream},
            });
        }
        return AgentResult::success({{"branches", arr}});
    }

private:
    project::WorkspaceService& workspace_;
    git::IGitService& gitService_;
};

class GitHubPrsTool final : public IAgentTool {
public:
    GitHubPrsTool(project::WorkspaceService& workspace, github::IGitHubService& githubService)
        : workspace_(workspace), githubService_(githubService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "github.prs",
            "github",
            "List open GitHub pull requests for the active repository",
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    AgentResult execute(const nlohmann::json&) override {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& pr : githubService_.listPullRequests(workspace_.rootPath())) {
            arr.push_back(pr.toJson());
        }
        return AgentResult::success({{"pullRequests", arr}});
    }

private:
    project::WorkspaceService& workspace_;
    github::IGitHubService& githubService_;
};

class GitHubIssuesTool final : public IAgentTool {
public:
    GitHubIssuesTool(project::WorkspaceService& workspace, github::IGitHubService& githubService)
        : workspace_(workspace), githubService_(githubService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "github.issues",
            "github",
            "List open GitHub issues for the active repository",
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    AgentResult execute(const nlohmann::json&) override {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& issue : githubService_.listIssues(workspace_.rootPath())) {
            arr.push_back(issue.toJson());
        }
        return AgentResult::success({{"issues", arr}});
    }

private:
    project::WorkspaceService& workspace_;
    github::IGitHubService& githubService_;
};

class ProjectToolchainTool final : public IAgentTool {
public:
    explicit ProjectToolchainTool(build::AsyncBuildService& buildService)
        : buildService_(buildService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.toolchain",
            "build",
            "Detect compiler, generator, JDK, and build tool for the active project",
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    AgentResult execute(const nlohmann::json&) override {
        return AgentResult::success(buildService_.detectToolchain().toJson());
    }

private:
    build::AsyncBuildService& buildService_;
};

class ProjectBuildActionTool final : public IAgentTool {
public:
    ProjectBuildActionTool(
        build::AsyncBuildService& buildService,
        build::BuildAction action,
        std::string toolName,
        std::string description)
        : buildService_(buildService),
          action_(action),
          toolName_(std::move(toolName)),
          description_(std::move(description)) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            toolName_,
            "build",
            description_,
            {
                {"type", "object"},
                {"properties", {
                    {"async", {{"type", "boolean"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        const bool asyncMode = args.value("async", false);
        const auto plan = buildService_.planAction(action_);
        if (!plan.valid) {
            return AgentResult::failure(plan.error);
        }
        if (asyncMode) {
            const bool started = buildService_.startAsync(action_);
            if (!started) {
                return AgentResult::failure("A build or run task is already active");
            }
            return AgentResult::success({
                {"started", true},
                {"action", build::toString(action_)},
                {"command", plan.displayCommand},
            });
        }
        const auto res = buildService_.runBlocking(action_);
        return AgentResult{
            res.ok(),
            {
                {"action", build::toString(action_)},
                {"command", plan.displayCommand},
                {"exitCode", res.exitCode},
                {"stdout", res.stdOut},
                {"stderr", res.stdErr},
            },
            res.ok() ? "" : ("Command exited with code " + std::to_string(res.exitCode)),
        };
    }

private:
    build::AsyncBuildService& buildService_;
    build::BuildAction action_;
    std::string toolName_;
    std::string description_;
};

class ThemeListTool final : public IAgentTool {
public:
    explicit ThemeListTool(theme::IThemeService& themeService)
        : themeService_(themeService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "theme.list",
            "theme",
            "List available themes and active theme definition",
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    AgentResult execute(const nlohmann::json&) override {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& info : themeService_.availableThemes()) {
            arr.push_back({{"id", info.id}, {"name", info.name}, {"variant", info.variant}});
        }
        return AgentResult::success({
            {"active", themeService_.activeThemeId()},
            {"themes", arr},
        });
    }

private:
    theme::IThemeService& themeService_;
};

class ThemeSetTool final : public IAgentTool {
public:
    ThemeSetTool(project::WorkspaceService& workspace, theme::IThemeService& themeService)
        : workspace_(workspace), themeService_(themeService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "theme.set",
            "theme",
            "Switch active UI/editor theme by id",
            {
                {"type", "object"},
                {"required", {"id"}},
                {"properties", {{"id", {{"type", "string"}}}}},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (!args.contains("id") || !args["id"].is_string()) {
            return AgentResult::failure("Parameter 'id' is required");
        }
        const std::string id = args["id"].get<std::string>();
        if (!themeService_.setTheme(id)) {
            return AgentResult::failure("Unknown theme id: " + id);
        }
        workspace_.updateConfig("theme", id);
        return AgentResult::success({{"active", id}});
    }

private:
    project::WorkspaceService& workspace_;
    theme::IThemeService& themeService_;
};

class ThemeColorSetTool final : public IAgentTool {
public:
    explicit ThemeColorSetTool(theme::IThemeService& themeService)
        : themeService_(themeService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "theme.color.set",
            "theme",
            "Override a single color token (e.g. ui.accent, syntax.keyword) with hex color",
            {
                {"type", "object"},
                {"required", {"key", "color"}},
                {"properties", {
                    {"key", {{"type", "string"}}},
                    {"color", {{"type", "string"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        if (!args.contains("key") || !args["key"].is_string() ||
            !args.contains("color") || !args["color"].is_string()) {
            return AgentResult::failure("Parameters 'key' and 'color' are required");
        }
        if (!themeService_.setColorOverride(args["key"].get<std::string>(), args["color"].get<std::string>())) {
            return AgentResult::failure("Invalid color token or hex format");
        }
        return AgentResult::success({{"key", args["key"]}, {"color", args["color"]}});
    }

private:
    theme::IThemeService& themeService_;
};

class ThemeResetTool final : public IAgentTool {
public:
    explicit ThemeResetTool(theme::IThemeService& themeService)
        : themeService_(themeService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "theme.reset",
            "theme",
            "Reset workspace color overrides to theme defaults",
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    AgentResult execute(const nlohmann::json&) override {
        themeService_.resetOverrides();
        return AgentResult::success({{"reset", true}});
    }

private:
    theme::IThemeService& themeService_;
};

class ProjectTargetsTool final : public IAgentTool {
public:
    explicit ProjectTargetsTool(project::WorkspaceService& workspace)
        : workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.targets",
            "project",
            "List project targets with optional kind and test filters",
            {
                {"type", "object"},
                {"properties", {
                    {"kind", {{"type", "string"}}},
                    {"excludeTests", {{"type", "boolean"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        const std::string kindFilter = args.value("kind", "");
        const bool excludeTests = args.value("excludeTests", false);

        nlohmann::json list = nlohmann::json::array();
        for (const auto& t : workspace_.metadata().targets) {
            if (!kindFilter.empty() && t.kind != kindFilter) {
                continue;
            }
            if (excludeTests) {
                std::string lower = t.name;
                std::transform(lower.begin(), lower.end(), lower.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (lower.find("test") != std::string::npos || lower.find("bench") != std::string::npos) {
                    continue;
                }
            }
            list.push_back({
                {"name", t.name},
                {"kind", t.kind},
                {"definedIn", t.definedIn},
                {"active", t.name == workspace_.config().activeTarget},
            });
        }
        return AgentResult::success({
            {"projectName", workspace_.metadata().projectName},
            {"projectRoot", workspace_.projectRoot().generic_string()},
            {"activeTarget", workspace_.config().activeTarget},
            {"count", list.size()},
            {"targets", list},
        });
    }

private:
    project::WorkspaceService& workspace_;
};

class ProjectArtifactsTool final : public IAgentTool {
public:
    explicit ProjectArtifactsTool(project::WorkspaceService& workspace)
        : workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.artifacts",
            "build",
            "List executable binaries currently present in the configured build directory",
            {
                {"type", "object"},
                {"properties", {
                    {"maxResults", {{"type", "integer"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        const std::size_t maxResults =
            args.contains("maxResults") && args["maxResults"].is_number_integer()
                ? static_cast<std::size_t>(std::clamp(args["maxResults"].get<int>(), 1, 200))
                : 100;

        const std::string buildDirStr =
            workspace_.config().buildDirectory.empty() ? "build" : workspace_.config().buildDirectory;
        std::filesystem::path buildDir(buildDirStr);
        if (!buildDir.is_absolute()) {
            buildDir = workspace_.projectRoot() / buildDir;
        }

        nlohmann::json artifacts = nlohmann::json::array();
        std::error_code ec;
        if (std::filesystem::is_directory(buildDir, ec)) {
            for (auto it = std::filesystem::recursive_directory_iterator(
                     buildDir, std::filesystem::directory_options::skip_permission_denied, ec);
                 !ec && it != std::filesystem::recursive_directory_iterator();
                 it.increment(ec)) {
                const auto name = it->path().filename().string();
                if (it->is_directory(ec)) {
                    if (name == "CMakeFiles" || name == "_deps" || name == ".git" || it.depth() >= 3) {
                        it.disable_recursion_pending();
                    }
                    continue;
                }
                if (it->is_regular_file(ec) && platform::isExecutableFile(it->path())) {
                    const auto ext = it->path().extension().string();
                    if (ext == ".so" || ext == ".dll" || ext == ".a" || ext == ".lib" ||
                        ext == ".cmake" || ext == ".sh" || ext == ".py") {
                        continue;
                    }
                    std::error_code relEc;
                    const auto rel = std::filesystem::relative(it->path(), buildDir, relEc);
                    artifacts.push_back({
                        {"name", name},
                        {"relativePath", relEc ? name : rel.generic_string()},
                        {"fullPath", it->path().generic_string()},
                        {"sizeBytes", it->file_size(relEc)},
                    });
                    if (artifacts.size() >= maxResults) {
                        break;
                    }
                }
            }
        }

        return AgentResult::success({
            {"buildDirectory", buildDir.generic_string()},
            {"count", artifacts.size()},
            {"artifacts", artifacts},
        });
    }

private:
    project::WorkspaceService& workspace_;
};

class ProjectPlanTool final : public IAgentTool {
public:
    explicit ProjectPlanTool(build::AsyncBuildService& buildService)
        : buildService_(buildService) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.plan",
            "build",
            "Dry-run preview of the exact command, working directory, and environment for configure/build/run/test",
            {
                {"type", "object"},
                {"properties", {
                    {"action", {{"type", "string"}, {"description", "configure, build, run, or test"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        const std::string actionStr = args.value("action", "run");
        build::BuildAction action = build::BuildAction::Run;
        if (actionStr == "configure") {
            action = build::BuildAction::Configure;
        } else if (actionStr == "build") {
            action = build::BuildAction::Build;
        } else if (actionStr == "test") {
            action = build::BuildAction::Test;
        } else if (actionStr != "run") {
            return AgentResult::failure("Unknown action: " + actionStr);
        }

        const auto plan = buildService_.planAction(action);
        return AgentResult{
            plan.valid,
            {
                {"action", build::toString(action)},
                {"valid", plan.valid},
                {"command", plan.displayCommand},
                {"args", plan.args},
                {"workingDir", plan.workingDir.generic_string()},
                {"envOverrides", plan.envOverrides},
            },
            plan.error,
        };
    }

private:
    build::AsyncBuildService& buildService_;
};

class ProjectScaffoldTool final : public IAgentTool {
public:
    ProjectScaffoldTool(
        const filesystem::IFileSystem& fileSystem,
        project::WorkspaceService& workspace)
        : scaffolder_(fileSystem), workspace_(workspace) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "project.scaffold",
            "project",
            "Create or sync CMakeLists.txt or Gradle build configuration from workspace settings",
            {
                {"type", "object"},
                {"properties", {
                    {"buildSystem", {{"type", "string"}, {"description", "cmake or gradle"}}},
                    {"projectName", {{"type", "string"}}},
                    {"standard", {{"type", "integer"}}},
                }},
            },
        };
    }

    AgentResult execute(const nlohmann::json& args) override {
        const std::string bs = args.value("buildSystem", "cmake");
        const std::string name = args.value("projectName", workspace_.metadata().projectName);
        if (bs == "gradle") {
            const int jvm = args.value("standard", 21);
            const auto res = scaffolder_.createGradleKotlin(workspace_.projectRoot(), name, jvm);
            if (!res.ok) {
                return AgentResult::failure(res.message);
            }
            workspace_.refresh();
            return AgentResult::success({{"file", res.targetFile.generic_string()}, {"message", res.message}});
        }
        const int cxx = args.value("standard", 20);
        const auto res = scaffolder_.syncOrCreateCMake(workspace_.projectRoot(), name, workspace_.config(), cxx);
        if (!res.ok) {
            return AgentResult::failure(res.message);
        }
        workspace_.refresh();
        return AgentResult::success({
            {"file", res.targetFile.generic_string()},
            {"createdNew", res.createdNew},
            {"message", res.message},
        });
    }

private:
    project::ProjectScaffolderService scaffolder_;
    project::WorkspaceService& workspace_;
};

class AxManifestTool final : public IAgentTool {
public:
    explicit AxManifestTool(const AgentToolRegistry& registry)
        : registry_(registry) {}

    AgentToolSpec spec() const override {
        return AgentToolSpec{
            "ax.manifest",
            "meta",
            "Return machine-readable JSON schema for all registered AX/AI tools",
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    AgentResult execute(const nlohmann::json&) override {
        return AgentResult::success(registry_.manifest());
    }

private:
    const AgentToolRegistry& registry_;
};

}

void registerBuiltInAgentTools(
    AgentToolRegistry& registry,
    const filesystem::IFileSystem& fileSystem,
    project::WorkspaceService& workspaceService,
    editor::EditorService* editorService,
    diff::AgentChangeReviewService* reviewService,
    git::IGitService* gitService,
    github::IGitHubService* githubService,
    build::AsyncBuildService* buildService,
    theme::IThemeService* themeService) {
    registry.registerTool(std::make_unique<ProjectInspectTool>(workspaceService));
    registry.registerTool(std::make_unique<ProjectTreeTool>(fileSystem, workspaceService));
    registry.registerTool(std::make_unique<ProjectTargetsTool>(workspaceService));
    registry.registerTool(std::make_unique<ProjectArtifactsTool>(workspaceService));
    registry.registerTool(std::make_unique<ProjectScaffoldTool>(fileSystem, workspaceService));
    registry.registerTool(std::make_unique<ConfigGetTool>(workspaceService));
    registry.registerTool(std::make_unique<ConfigSetTool>(workspaceService));
    registry.registerTool(std::make_unique<CodeReadTool>(fileSystem, workspaceService));
    registry.registerTool(std::make_unique<CodeWriteTool>(fileSystem, workspaceService, editorService, reviewService));
    registry.registerTool(std::make_unique<CodePatchTool>(fileSystem, workspaceService, editorService, reviewService));
    registry.registerTool(std::make_unique<CodeSearchTool>(fileSystem, workspaceService));
    if (gitService != nullptr) {
        registry.registerTool(std::make_unique<GitStatusTool>(workspaceService, *gitService));
        registry.registerTool(std::make_unique<GitDiffTool>(workspaceService, *gitService));
        registry.registerTool(std::make_unique<GitBranchesTool>(workspaceService, *gitService));
    }
    if (githubService != nullptr) {
        registry.registerTool(std::make_unique<GitHubPrsTool>(workspaceService, *githubService));
        registry.registerTool(std::make_unique<GitHubIssuesTool>(workspaceService, *githubService));
    }
    if (buildService != nullptr) {
        registry.registerTool(std::make_unique<ProjectToolchainTool>(*buildService));
        registry.registerTool(std::make_unique<ProjectPlanTool>(*buildService));
        registry.registerTool(std::make_unique<ProjectBuildActionTool>(
            *buildService, build::BuildAction::Configure, "project.configure", "Configure project build system"));
        registry.registerTool(std::make_unique<ProjectBuildActionTool>(
            *buildService, build::BuildAction::Build, "project.build", "Build active project target"));
        registry.registerTool(std::make_unique<ProjectBuildActionTool>(
            *buildService, build::BuildAction::Run, "project.run", "Run active executable target"));
        registry.registerTool(std::make_unique<ProjectBuildActionTool>(
            *buildService, build::BuildAction::Test, "project.test", "Execute project test suite"));
    }
    if (themeService != nullptr) {
        registry.registerTool(std::make_unique<ThemeListTool>(*themeService));
        registry.registerTool(std::make_unique<ThemeSetTool>(workspaceService, *themeService));
        registry.registerTool(std::make_unique<ThemeColorSetTool>(*themeService));
        registry.registerTool(std::make_unique<ThemeResetTool>(*themeService));
    }
    registry.registerTool(std::make_unique<AxManifestTool>(registry));
}

}
