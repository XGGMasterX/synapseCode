#include "synapse/core/git/GitCliService.hpp"
#include "synapse/core/events/Events.hpp"

#include <algorithm>
#include <regex>
#include <sstream>

namespace synapse::core::git {

namespace {

std::string trim(std::string value) {
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r' || value.back() == ' ')) {
        value.pop_back();
    }
    while (!value.empty() && value.front() == ' ') {
        value.erase(value.begin());
    }
    return value;
}

GitFileState classifyCode(char indexCode, char worktreeCode) {
    if (indexCode == 'U' || worktreeCode == 'U' ||
        (indexCode == 'A' && worktreeCode == 'A') ||
        (indexCode == 'D' && worktreeCode == 'D')) {
        return GitFileState::Conflicted;
    }
    if (indexCode == '?' && worktreeCode == '?') {
        return GitFileState::Created;
    }
    if (worktreeCode == 'D' || indexCode == 'D') {
        return GitFileState::Deleted;
    }
    if (indexCode == 'A') {
        return GitFileState::Created;
    }
    if (indexCode == 'M' || worktreeCode == 'M' ||
        indexCode == 'R' || worktreeCode == 'R' ||
        indexCode == 'C' || worktreeCode == 'C' ||
        indexCode == 'T' || worktreeCode == 'T') {
        return GitFileState::Modified;
    }
    return GitFileState::Unmodified;
}

int statePriority(GitFileState s) {
    switch (s) {
        case GitFileState::Conflicted:
            return 4;
        case GitFileState::Deleted:
            return 3;
        case GitFileState::Modified:
            return 2;
        case GitFileState::Created:
            return 1;
        case GitFileState::Unmodified:
        default:
            return 0;
    }
}

}

std::string toString(GitFileState state) {
    switch (state) {
        case GitFileState::Created:
            return "created";
        case GitFileState::Modified:
            return "modified";
        case GitFileState::Deleted:
            return "deleted";
        case GitFileState::Conflicted:
            return "conflicted";
        case GitFileState::Unmodified:
        default:
            return "unmodified";
    }
}

nlohmann::json GitRepoSummary::toJson() const {
    nlohmann::json filesJson = nlohmann::json::array();
    for (const auto& f : files) {
        filesJson.push_back({
            {"path", f.relativePath},
            {"state", toString(f.effectiveState)},
            {"staged", f.staged},
            {"unstaged", f.unstaged},
        });
    }
    return nlohmann::json{
        {"isRepo", isRepo},
        {"repoRoot", repoRoot.generic_string()},
        {"branch", branch},
        {"remoteUrl", remoteUrl},
        {"ahead", ahead},
        {"behind", behind},
        {"files", filesJson},
    };
}

GitCliService::GitCliService(
    const process::IProcessRunner& processRunner,
    events::IEventBus* eventBus)
    : processRunner_(processRunner), eventBus_(eventBus) {}

GitRepoSummary GitCliService::parsePorcelainOutput(
    const std::filesystem::path& repoRoot,
    const std::string& porcelainOutput) {
    GitRepoSummary summary;
    summary.isRepo = true;
    summary.repoRoot = repoRoot;

    std::istringstream stream(porcelainOutput);
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        if (line.rfind("## ", 0) == 0) {
            const std::string header = line.substr(3);
            std::smatch match;
            static const std::regex noCommitsRegex(R"(No commits yet on ([^\s.]+))");
            if (std::regex_search(header, match, noCommitsRegex)) {
                summary.branch = match[1].str();
            } else {
                const std::size_t dots = header.find("...");
                const std::size_t space = header.find(' ');
                if (dots != std::string::npos) {
                    summary.branch = header.substr(0, dots);
                } else if (space != std::string::npos) {
                    summary.branch = header.substr(0, space);
                } else {
                    summary.branch = header;
                }
            }

            static const std::regex aheadRegex(R"(ahead ([0-9]+))");
            static const std::regex behindRegex(R"(behind ([0-9]+))");
            if (std::regex_search(header, match, aheadRegex)) {
                summary.ahead = std::stoi(match[1].str());
            }
            if (std::regex_search(header, match, behindRegex)) {
                summary.behind = std::stoi(match[1].str());
            }
            continue;
        }

        if (line.size() < 4) {
            continue;
        }
        const char indexCode = line[0];
        const char worktreeCode = line[1];
        std::string relPath = line.substr(3);
        const std::size_t arrow = relPath.find(" -> ");
        if (arrow != std::string::npos) {
            relPath = relPath.substr(arrow + 4);
        }
        if (relPath.size() >= 2 && relPath.front() == '"' && relPath.back() == '"') {
            relPath = relPath.substr(1, relPath.size() - 2);
        }

        GitFileStatus st;
        st.relativePath = relPath;
        st.absolutePath = repoRoot / relPath;
        st.indexCode = indexCode;
        st.worktreeCode = worktreeCode;
        st.effectiveState = classifyCode(indexCode, worktreeCode);
        st.staged = (indexCode != ' ' && indexCode != '?');
        st.unstaged = (worktreeCode != ' ' || (indexCode == '?' && worktreeCode == '?'));

        summary.statusByRelativePath[relPath] = st.effectiveState;
        summary.files.push_back(std::move(st));
    }

    return summary;
}

GitRepoSummary GitCliService::computeSummary(const std::filesystem::path& workspaceRoot) const {
    GitRepoSummary result;
    if (workspaceRoot.empty()) {
        return result;
    }

    const auto topLevel = processRunner_.run(
        {"git", "rev-parse", "--show-toplevel"},
        workspaceRoot);
    if (!topLevel.ok()) {
        return result;
    }

    const std::filesystem::path repoRoot(trim(topLevel.stdOut));
    const auto statusRes = processRunner_.run(
        {"git", "status", "--porcelain=v1", "-b", "-uall"},
        repoRoot);
    if (!statusRes.ok()) {
        return result;
    }

    result = parsePorcelainOutput(repoRoot, statusRes.stdOut);

    const auto remoteRes = processRunner_.run(
        {"git", "remote", "get-url", "origin"},
        repoRoot);
    if (remoteRes.ok()) {
        result.remoteUrl = trim(remoteRes.stdOut);
    }
    return result;
}

bool GitCliService::applySummary(GitRepoSummary nextSummary) {
    bool changed =
        summary_.isRepo != nextSummary.isRepo ||
        summary_.repoRoot != nextSummary.repoRoot ||
        summary_.branch != nextSummary.branch ||
        summary_.remoteUrl != nextSummary.remoteUrl ||
        summary_.ahead != nextSummary.ahead ||
        summary_.behind != nextSummary.behind ||
        summary_.files.size() != nextSummary.files.size();

    if (!changed) {
        for (std::size_t i = 0; i < summary_.files.size(); ++i) {
            const auto& a = summary_.files[i];
            const auto& b = nextSummary.files[i];
            if (a.relativePath != b.relativePath ||
                a.effectiveState != b.effectiveState ||
                a.staged != b.staged ||
                a.unstaged != b.unstaged) {
                changed = true;
                break;
            }
        }
    }

    summary_ = std::move(nextSummary);
    if (changed && eventBus_ != nullptr) {
        eventBus_->publish(events::GitStatusUpdatedEvent{summary_.branch, summary_.files.size()});
    }
    return changed;
}

GitRepoSummary GitCliService::refresh(const std::filesystem::path& workspaceRoot) {
    auto next = computeSummary(workspaceRoot);
    summary_ = std::move(next);
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::GitStatusUpdatedEvent{summary_.branch, summary_.files.size()});
    }
    return summary_;
}

const GitRepoSummary& GitCliService::summary() const noexcept {
    return summary_;
}

GitFileState GitCliService::fileState(const std::filesystem::path& absolutePath) const {
    if (!summary_.isRepo || summary_.repoRoot.empty()) {
        return GitFileState::Unmodified;
    }
    std::error_code ec;
    const auto rel = std::filesystem::relative(absolutePath, summary_.repoRoot, ec);
    if (ec) {
        return GitFileState::Unmodified;
    }
    const std::string key = rel.generic_string();
    if (const auto it = summary_.statusByRelativePath.find(key); it != summary_.statusByRelativePath.end()) {
        return it->second;
    }
    return GitFileState::Unmodified;
}

GitFileState GitCliService::directoryState(const std::filesystem::path& absoluteDirPath) const {
    if (!summary_.isRepo || summary_.repoRoot.empty()) {
        return GitFileState::Unmodified;
    }
    std::error_code ec;
    const auto rel = std::filesystem::relative(absoluteDirPath, summary_.repoRoot, ec);
    if (ec) {
        return GitFileState::Unmodified;
    }
    std::string prefix = rel.generic_string();
    if (prefix == ".") {
        prefix.clear();
    } else if (!prefix.empty() && prefix.back() != '/') {
        prefix.push_back('/');
    }

    GitFileState best = GitFileState::Unmodified;
    for (const auto& [path, state] : summary_.statusByRelativePath) {
        if (prefix.empty() || path.rfind(prefix, 0) == 0) {
            if (statePriority(state) > statePriority(best)) {
                best = state;
            }
        }
    }
    return best;
}

std::string GitCliService::fileDiff(
    const std::filesystem::path& workspaceRoot,
    const std::string& relativePath,
    bool staged) const {
    const std::filesystem::path workDir =
        (summary_.isRepo && !summary_.repoRoot.empty()) ? summary_.repoRoot : workspaceRoot;
    std::vector<std::string> args = {"git", "diff"};
    if (staged) {
        args.push_back("--cached");
    } else {
        args.push_back("HEAD");
    }
    args.push_back("--");
    args.push_back(relativePath);
    auto res = processRunner_.run(args, workDir);
    if (!res.ok() && !staged) {
        res = processRunner_.run({"git", "diff", "--", relativePath}, workDir);
    }
    return res.stdOut;
}

std::optional<std::string> GitCliService::fileContentAtHead(
    const std::filesystem::path& workspaceRoot,
    const std::string& relativePath) const {
    if (relativePath.empty()) {
        return std::nullopt;
    }
    const std::filesystem::path workDir =
        (summary_.isRepo && !summary_.repoRoot.empty()) ? summary_.repoRoot : workspaceRoot;
    std::string normalized = relativePath;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    const auto res = processRunner_.run({"git", "show", "HEAD:" + normalized}, workDir);
    if (!res.ok()) {
        return std::nullopt;
    }
    return res.stdOut;
}

GitActionResult GitCliService::runAction(
    const std::filesystem::path& workspaceRoot,
    const std::vector<std::string>& args,
    bool refreshAfter) {
    const auto res = processRunner_.run(args, workspaceRoot);
    if (refreshAfter) {
        refresh(workspaceRoot);
    }
    return GitActionResult{res.ok(), res.stdOut, res.stdErr};
}

GitActionResult GitCliService::stageFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) {
    return runAction(workspaceRoot, {"git", "add", "--", relativePath});
}

GitActionResult GitCliService::unstageFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) {
    return runAction(workspaceRoot, {"git", "restore", "--staged", "--", relativePath});
}

GitActionResult GitCliService::stageAll(const std::filesystem::path& workspaceRoot) {
    return runAction(workspaceRoot, {"git", "add", "-A"});
}

GitActionResult GitCliService::discardFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) {
    return runAction(workspaceRoot, {"git", "checkout", "--", relativePath});
}

GitActionResult GitCliService::commit(const std::filesystem::path& workspaceRoot, const std::string& message) {
    if (trim(message).empty()) {
        return GitActionResult{false, {}, "Commit message cannot be empty"};
    }
    return runAction(workspaceRoot, {"git", "commit", "-m", message});
}

std::vector<GitBranchInfo> GitCliService::listBranches(const std::filesystem::path& workspaceRoot) const {
    std::vector<GitBranchInfo> branches;
    const auto res = processRunner_.run(
        {"git", "branch", "--format=%(HEAD)|%(refname:short)|%(upstream:short)"},
        workspaceRoot);
    if (!res.ok()) {
        return branches;
    }
    std::istringstream stream(res.stdOut);
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::size_t p1 = line.find('|');
        if (p1 == std::string::npos) {
            continue;
        }
        const std::size_t p2 = line.find('|', p1 + 1);
        GitBranchInfo info;
        info.isCurrent = (line.substr(0, p1) == "*");
        if (p2 == std::string::npos) {
            info.name = line.substr(p1 + 1);
        } else {
            info.name = line.substr(p1 + 1, p2 - p1 - 1);
            info.upstream = line.substr(p2 + 1);
        }
        if (!info.name.empty()) {
            branches.push_back(std::move(info));
        }
    }
    return branches;
}

GitActionResult GitCliService::checkoutBranch(
    const std::filesystem::path& workspaceRoot,
    const std::string& branchName) {
    return runAction(workspaceRoot, {"git", "checkout", branchName});
}

GitActionResult GitCliService::createBranch(
    const std::filesystem::path& workspaceRoot,
    const std::string& branchName) {
    return runAction(workspaceRoot, {"git", "checkout", "-b", branchName});
}

GitActionResult GitCliService::fetch(const std::filesystem::path& workspaceRoot) {
    return runAction(workspaceRoot, {"git", "fetch", "--all", "--prune"});
}

GitActionResult GitCliService::pull(const std::filesystem::path& workspaceRoot) {
    return runAction(workspaceRoot, {"git", "pull"});
}

GitActionResult GitCliService::push(const std::filesystem::path& workspaceRoot, bool setUpstream) {
    if (setUpstream && !summary_.branch.empty()) {
        return runAction(workspaceRoot, {"git", "push", "-u", "origin", summary_.branch});
    }
    return runAction(workspaceRoot, {"git", "push"});
}

std::vector<GitCommitInfo> GitCliService::recentCommits(
    const std::filesystem::path& workspaceRoot,
    std::size_t limit) const {
    std::vector<GitCommitInfo> commits;
    const auto res = processRunner_.run(
        {"git", "log", "-n", std::to_string(limit), "--pretty=format:%h|%s|%an|%ar"},
        workspaceRoot);
    if (!res.ok()) {
        return commits;
    }
    std::istringstream stream(res.stdOut);
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::size_t p1 = line.find('|');
        const std::size_t p2 = p1 != std::string::npos ? line.find('|', p1 + 1) : std::string::npos;
        const std::size_t p3 = p2 != std::string::npos ? line.find('|', p2 + 1) : std::string::npos;
        if (p1 == std::string::npos || p2 == std::string::npos || p3 == std::string::npos) {
            continue;
        }
        commits.push_back(GitCommitInfo{
            line.substr(0, p1),
            line.substr(p1 + 1, p2 - p1 - 1),
            line.substr(p2 + 1, p3 - p2 - 1),
            line.substr(p3 + 1),
        });
    }
    return commits;
}

}
