#pragma once

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace synapse::core::github {

struct GitHubAuthState {
    bool ghInstalled{false};
    bool authenticated{false};
    std::string username;
    std::string host{"github.com"};
    std::string error;

    nlohmann::json toJson() const;
};

struct GitHubRepoInfo {
    bool available{false};
    std::string nameWithOwner;
    std::string url;
    std::string defaultBranch;
    bool isPrivate{false};

    nlohmann::json toJson() const;
};

struct GitHubPullRequest {
    int number{0};
    std::string title;
    std::string state;
    std::string author;
    std::string headBranch;
    std::string baseBranch;
    std::string url;
    bool isDraft{false};

    nlohmann::json toJson() const;
};

struct GitHubIssue {
    int number{0};
    std::string title;
    std::string state;
    std::string author;
    std::string url;
    std::vector<std::string> labels;

    nlohmann::json toJson() const;
};

struct GitHubWorkflowRun {
    std::string id;
    std::string name;
    std::string status;
    std::string conclusion;
    std::string branch;
    std::string url;

    nlohmann::json toJson() const;
};

struct GitHubActionResult {
    bool ok{false};
    std::string output;
    std::string error;
};

class IGitHubService {
public:
    virtual ~IGitHubService() = default;

    virtual GitHubAuthState checkAuth(const std::filesystem::path& workspaceRoot) const = 0;
    virtual GitHubActionResult loginWithToken(const std::string& token) const = 0;
    virtual GitHubRepoInfo repoInfo(const std::filesystem::path& workspaceRoot) const = 0;

    virtual std::vector<GitHubPullRequest> listPullRequests(const std::filesystem::path& workspaceRoot) const = 0;
    virtual GitHubActionResult createPullRequest(
        const std::filesystem::path& workspaceRoot,
        const std::string& title,
        const std::string& body,
        const std::string& baseBranch = {},
        bool draft = false) const = 0;
    virtual GitHubActionResult checkoutPullRequest(
        const std::filesystem::path& workspaceRoot,
        int prNumber) const = 0;

    virtual std::vector<GitHubIssue> listIssues(const std::filesystem::path& workspaceRoot) const = 0;
    virtual GitHubActionResult createIssue(
        const std::filesystem::path& workspaceRoot,
        const std::string& title,
        const std::string& body) const = 0;

    virtual std::vector<GitHubWorkflowRun> listWorkflowRuns(const std::filesystem::path& workspaceRoot) const = 0;
};

}
