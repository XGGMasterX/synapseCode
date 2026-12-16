#pragma once

#include <cstddef>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace synapse::core::git {

enum class GitFileState {
    Unmodified,
    Created,
    Modified,
    Deleted,
    Conflicted
};

struct GitFileStatus {
    std::string relativePath;
    std::filesystem::path absolutePath;
    char indexCode{' '};
    char worktreeCode{' '};
    GitFileState effectiveState{GitFileState::Unmodified};
    bool staged{false};
    bool unstaged{false};
};

struct GitBranchInfo {
    std::string name;
    bool isCurrent{false};
    std::string upstream;
};

struct GitCommitInfo {
    std::string shortHash;
    std::string subject;
    std::string author;
    std::string relativeDate;
};

struct GitRepoSummary {
    bool isRepo{false};
    std::filesystem::path repoRoot;
    std::string branch;
    std::string remoteUrl;
    int ahead{0};
    int behind{0};
    std::vector<GitFileStatus> files;
    std::unordered_map<std::string, GitFileState> statusByRelativePath;

    nlohmann::json toJson() const;
};

struct GitActionResult {
    bool ok{false};
    std::string output;
    std::string error;
};

std::string toString(GitFileState state);

class IGitService {
public:
    virtual ~IGitService() = default;

    virtual GitRepoSummary refresh(const std::filesystem::path& workspaceRoot) = 0;
    virtual GitRepoSummary computeSummary(const std::filesystem::path& workspaceRoot) const = 0;
    virtual bool applySummary(GitRepoSummary nextSummary) = 0;
    virtual const GitRepoSummary& summary() const noexcept = 0;
    virtual GitFileState fileState(const std::filesystem::path& absolutePath) const = 0;
    virtual GitFileState directoryState(const std::filesystem::path& absoluteDirPath) const = 0;

    virtual std::string fileDiff(const std::filesystem::path& workspaceRoot, const std::string& relativePath, bool staged = false) const = 0;
    virtual std::optional<std::string> fileContentAtHead(const std::filesystem::path& workspaceRoot, const std::string& relativePath) const = 0;
    virtual GitActionResult stageFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) = 0;
    virtual GitActionResult unstageFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) = 0;
    virtual GitActionResult stageAll(const std::filesystem::path& workspaceRoot) = 0;
    virtual GitActionResult discardFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) = 0;
    virtual GitActionResult commit(const std::filesystem::path& workspaceRoot, const std::string& message) = 0;

    virtual std::vector<GitBranchInfo> listBranches(const std::filesystem::path& workspaceRoot) const = 0;
    virtual GitActionResult checkoutBranch(const std::filesystem::path& workspaceRoot, const std::string& branchName) = 0;
    virtual GitActionResult createBranch(const std::filesystem::path& workspaceRoot, const std::string& branchName) = 0;
    virtual GitActionResult fetch(const std::filesystem::path& workspaceRoot) = 0;
    virtual GitActionResult pull(const std::filesystem::path& workspaceRoot) = 0;
    virtual GitActionResult push(const std::filesystem::path& workspaceRoot, bool setUpstream = false) = 0;
    virtual std::vector<GitCommitInfo> recentCommits(const std::filesystem::path& workspaceRoot, std::size_t limit = 15) const = 0;
};

}
