#pragma once

#include "synapse/core/github/IGitHubService.hpp"
#include "synapse/core/process/IProcessRunner.hpp"

namespace synapse::core::github {

class GhCliGitHubService final : public IGitHubService {
public:
    explicit GhCliGitHubService(const process::IProcessRunner& processRunner);

    GitHubAuthState checkAuth(const std::filesystem::path& workspaceRoot) const override;
    GitHubActionResult loginWithToken(const std::string& token) const override;
    GitHubRepoInfo repoInfo(const std::filesystem::path& workspaceRoot) const override;

    std::vector<GitHubPullRequest> listPullRequests(const std::filesystem::path& workspaceRoot) const override;
    GitHubActionResult createPullRequest(
        const std::filesystem::path& workspaceRoot,
        const std::string& title,
        const std::string& body,
        const std::string& baseBranch = {},
        bool draft = false) const override;
    GitHubActionResult checkoutPullRequest(
        const std::filesystem::path& workspaceRoot,
        int prNumber) const override;

    std::vector<GitHubIssue> listIssues(const std::filesystem::path& workspaceRoot) const override;
    GitHubActionResult createIssue(
        const std::filesystem::path& workspaceRoot,
        const std::string& title,
        const std::string& body) const override;

    std::vector<GitHubWorkflowRun> listWorkflowRuns(const std::filesystem::path& workspaceRoot) const override;

    static std::vector<GitHubPullRequest> parsePullRequestsJson(const std::string& rawJson);
    static std::vector<GitHubIssue> parseIssuesJson(const std::string& rawJson);
    static std::vector<GitHubWorkflowRun> parseWorkflowRunsJson(const std::string& rawJson);

private:
    const process::IProcessRunner& processRunner_;
};

}
