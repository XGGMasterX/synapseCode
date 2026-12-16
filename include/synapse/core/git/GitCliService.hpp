#pragma once

#include "synapse/core/events/IEventBus.hpp"
#include "synapse/core/git/IGitService.hpp"
#include "synapse/core/process/IProcessRunner.hpp"

namespace synapse::core::git {

class GitCliService final : public IGitService {
public:
    GitCliService(
        const process::IProcessRunner& processRunner,
        events::IEventBus* eventBus = nullptr);

    GitRepoSummary refresh(const std::filesystem::path& workspaceRoot) override;
    GitRepoSummary computeSummary(const std::filesystem::path& workspaceRoot) const override;
    bool applySummary(GitRepoSummary nextSummary) override;
    const GitRepoSummary& summary() const noexcept override;
    GitFileState fileState(const std::filesystem::path& absolutePath) const override;
    GitFileState directoryState(const std::filesystem::path& absoluteDirPath) const override;

    std::string fileDiff(
        const std::filesystem::path& workspaceRoot,
        const std::string& relativePath,
        bool staged = false) const override;
    std::optional<std::string> fileContentAtHead(
        const std::filesystem::path& workspaceRoot,
        const std::string& relativePath) const override;
    GitActionResult stageFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) override;
    GitActionResult unstageFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) override;
    GitActionResult stageAll(const std::filesystem::path& workspaceRoot) override;
    GitActionResult discardFile(const std::filesystem::path& workspaceRoot, const std::string& relativePath) override;
    GitActionResult commit(const std::filesystem::path& workspaceRoot, const std::string& message) override;

    std::vector<GitBranchInfo> listBranches(const std::filesystem::path& workspaceRoot) const override;
    GitActionResult checkoutBranch(const std::filesystem::path& workspaceRoot, const std::string& branchName) override;
    GitActionResult createBranch(const std::filesystem::path& workspaceRoot, const std::string& branchName) override;
    GitActionResult fetch(const std::filesystem::path& workspaceRoot) override;
    GitActionResult pull(const std::filesystem::path& workspaceRoot) override;
    GitActionResult push(const std::filesystem::path& workspaceRoot, bool setUpstream = false) override;
    std::vector<GitCommitInfo> recentCommits(
        const std::filesystem::path& workspaceRoot,
        std::size_t limit = 15) const override;

    static GitRepoSummary parsePorcelainOutput(
        const std::filesystem::path& repoRoot,
        const std::string& porcelainOutput);

private:
    GitActionResult runAction(
        const std::filesystem::path& workspaceRoot,
        const std::vector<std::string>& args,
        bool refreshAfter = true);

    const process::IProcessRunner& processRunner_;
    events::IEventBus* eventBus_{nullptr};
    GitRepoSummary summary_;
};

}
