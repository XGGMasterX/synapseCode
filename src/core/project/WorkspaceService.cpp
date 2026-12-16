#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/events/Events.hpp"

#include <algorithm>
#include <unordered_set>

namespace synapse::core::project {

namespace {

bool isIgnoredDiscoveryDir(const std::string& name) {
    static const std::unordered_set<std::string> kIgnored{
        ".git", ".local", ".synapsecode", ".gradle", ".idea", ".vscode",
        ".cache", "build", "out", "target", "node_modules", "__pycache__", "_deps"};
    return kIgnored.contains(name) || name.rfind("cmake-build-", 0) == 0;
}

std::string toLowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool isTestLikeName(const std::string& name) {
    const std::string lower = toLowerCopy(name);
    return lower.find("test") != std::string::npos ||
           lower.find("bench") != std::string::npos ||
           lower.find("mock") != std::string::npos;
}

bool isRunnableKind(const std::string& kind) {
    return kind == "executable" || kind == "gradle_application" || kind == "spring_boot";
}

std::string chooseDefaultTarget(const ProjectMetadata& meta) {
    if (meta.targets.empty()) {
        return {};
    }
    for (const auto& t : meta.targets) {
        if (isRunnableKind(t.kind) && t.name == meta.projectName) {
            return t.name;
        }
    }
    for (const auto& t : meta.targets) {
        if (isRunnableKind(t.kind) && !isTestLikeName(t.name)) {
            return t.name;
        }
    }
    for (const auto& t : meta.targets) {
        if (isRunnableKind(t.kind)) {
            return t.name;
        }
    }
    return meta.targets.front().name;
}

}

WorkspaceService::WorkspaceService(
    const filesystem::IFileSystem& fileSystem,
    const ProjectAnalyzerRegistry& analyzerRegistry,
    events::IEventBus* eventBus)
    : fileSystem_(fileSystem),
      analyzerRegistry_(analyzerRegistry),
      eventBus_(eventBus) {}

bool WorkspaceService::hasBuildMarker(const std::filesystem::path& dir) const {
    return fileSystem_.isRegularFile(dir / "CMakeLists.txt") ||
           fileSystem_.isRegularFile(dir / "settings.gradle.kts") ||
           fileSystem_.isRegularFile(dir / "settings.gradle") ||
           fileSystem_.isRegularFile(dir / "build.gradle.kts") ||
           fileSystem_.isRegularFile(dir / "build.gradle");
}

void WorkspaceService::discoverNestedProjectRoots() {
    discoveredProjectRoots_.clear();
    if (rootPath_.empty() || !fileSystem_.isDirectory(rootPath_)) {
        return;
    }

    auto appendUnique = [&](const std::filesystem::path& candidate) {
        std::error_code ec;
        const auto canon = std::filesystem::weakly_canonical(candidate, ec);
        const auto norm = ec ? candidate : canon;
        if (std::find(discoveredProjectRoots_.begin(), discoveredProjectRoots_.end(), norm) ==
            discoveredProjectRoots_.end()) {
            discoveredProjectRoots_.push_back(norm);
        }
    };

    if (hasBuildMarker(rootPath_)) {
        appendUnique(rootPath_);
    }

    for (const auto& entry1 : fileSystem_.listDirectory(rootPath_, true)) {
        if (!entry1.isDirectory || isIgnoredDiscoveryDir(entry1.name)) {
            continue;
        }
        if (hasBuildMarker(entry1.path)) {
            appendUnique(entry1.path);
            continue;
        }
        for (const auto& entry2 : fileSystem_.listDirectory(entry1.path, true)) {
            if (!entry2.isDirectory || isIgnoredDiscoveryDir(entry2.name)) {
                continue;
            }
            if (hasBuildMarker(entry2.path)) {
                appendUnique(entry2.path);
            }
        }
    }
}

std::filesystem::path WorkspaceService::resolveConfiguredProjectRoot() const {
    if (!config_.projectRoot.empty() && config_.projectRoot != "auto") {
        std::filesystem::path candidate(config_.projectRoot);
        if (!candidate.is_absolute()) {
            candidate = rootPath_ / candidate;
        }
        if (fileSystem_.isRegularFile(candidate)) {
            candidate = candidate.parent_path();
        }
        if (fileSystem_.isDirectory(candidate)) {
            std::error_code ec;
            const auto canon = std::filesystem::weakly_canonical(candidate, ec);
            return ec ? candidate : canon;
        }
    }

    if (!discoveredProjectRoots_.empty()) {
        return discoveredProjectRoots_.front();
    }
    return rootPath_;
}

bool WorkspaceService::openWorkspace(
    const std::filesystem::path& rootPath,
    const std::filesystem::path& explicitProjectRoot) {
    if (!fileSystem_.isDirectory(rootPath)) {
        return false;
    }
    std::error_code ec;
    const auto canonical = std::filesystem::weakly_canonical(rootPath, ec);
    rootPath_ = ec ? rootPath : canonical;

    loadConfig();
    if (!explicitProjectRoot.empty()) {
        std::filesystem::path normalized = explicitProjectRoot;
        if (fileSystem_.isRegularFile(normalized)) {
            normalized = normalized.parent_path();
        }
        if (!normalized.is_absolute() && fileSystem_.isRegularFile(rootPath_ / normalized)) {
            normalized = normalized.parent_path();
        }
        config_.projectRoot = normalized.generic_string();
        saveConfig();
    }
    return refresh();
}

bool WorkspaceService::setProjectRoot(const std::filesystem::path& projectRoot) {
    if (rootPath_.empty()) {
        return false;
    }
    if (projectRoot.empty() || projectRoot == "auto") {
        config_.projectRoot = "auto";
    } else {
        std::filesystem::path candidate = projectRoot;
        if (!candidate.is_absolute()) {
            candidate = rootPath_ / candidate;
        }
        if (fileSystem_.isRegularFile(candidate)) {
            candidate = candidate.parent_path();
        }
        if (!fileSystem_.isDirectory(candidate)) {
            return false;
        }
        std::error_code ec;
        const auto canon = std::filesystem::weakly_canonical(candidate, ec);
        const auto rel = std::filesystem::relative(ec ? candidate : canon, rootPath_, ec);
        if (!ec && !rel.empty() && rel.generic_string().rfind("..", 0) != 0) {
            config_.projectRoot = rel.generic_string();
        } else {
            config_.projectRoot = (ec ? candidate : canon).generic_string();
        }
    }
    saveConfig();
    return refresh();
}

bool WorkspaceService::refresh() {
    if (rootPath_.empty() || !fileSystem_.isDirectory(rootPath_)) {
        return false;
    }
    loadConfig();
    discoverNestedProjectRoots();
    projectRoot_ = resolveConfiguredProjectRoot();
    metadata_ = analyzerRegistry_.analyzeWorkspace(projectRoot_);
    fileTree_ = fileSystem_.listTree(rootPath_, 6);

    if (config_.activeTarget.empty() && !metadata_.targets.empty()) {
        config_.activeTarget = chooseDefaultTarget(metadata_);
    }
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::WorkspaceLoadedEvent{rootPath_, metadata_.projectName});
    }
    return true;
}

const std::filesystem::path& WorkspaceService::rootPath() const noexcept {
    return rootPath_;
}

const std::filesystem::path& WorkspaceService::projectRoot() const noexcept {
    return projectRoot_.empty() ? rootPath_ : projectRoot_;
}

const std::vector<std::filesystem::path>& WorkspaceService::discoveredProjectRoots() const noexcept {
    return discoveredProjectRoots_;
}

const ProjectMetadata& WorkspaceService::metadata() const noexcept {
    return metadata_;
}

const filesystem::FileEntry& WorkspaceService::fileTree() const noexcept {
    return fileTree_;
}

const WorkspaceConfig& WorkspaceService::config() const noexcept {
    return config_;
}

std::filesystem::path WorkspaceService::configFilePath() const {
    return rootPath_ / ".synapsecode" / "workspace.json";
}

void WorkspaceService::loadConfig() {
    config_ = WorkspaceConfig{};
    const auto raw = fileSystem_.readText(configFilePath());
    if (!raw.has_value()) {
        return;
    }
    try {
        config_ = WorkspaceConfig::fromJson(nlohmann::json::parse(*raw));
    } catch (const nlohmann::json::exception&) {
    }
}

bool WorkspaceService::updateConfig(const std::string& key, const nlohmann::json& value) {
    if (key == "projectRoot" && value.is_string()) {
        return setProjectRoot(value.get<std::string>());
    }
    if (!config_.setValue(key, value)) {
        return false;
    }
    if (!rootPath_.empty()) {
        saveConfig();
    }
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::ConfigUpdatedEvent{key, value.dump()});
    }
    return true;
}

bool WorkspaceService::saveConfig() {
    if (rootPath_.empty()) {
        return false;
    }
    return fileSystem_.writeText(configFilePath(), config_.toJson().dump(2) + "\n");
}

}
