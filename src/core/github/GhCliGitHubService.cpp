#include "synapse/core/github/GhCliGitHubService.hpp"

#include <regex>

namespace synapse::core::github {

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

}

nlohmann::json GitHubAuthState::toJson() const {
    return {
        {"ghInstalled", ghInstalled},
        {"authenticated", authenticated},
        {"username", username},
        {"host", host},
        {"error", error},
    };
}

nlohmann::json GitHubRepoInfo::toJson() const {
    return {
        {"available", available},
        {"nameWithOwner", nameWithOwner},
        {"url", url},
        {"defaultBranch", defaultBranch},
        {"isPrivate", isPrivate},
    };
}

nlohmann::json GitHubPullRequest::toJson() const {
    return {
        {"number", number},
        {"title", title},
        {"state", state},
        {"author", author},
        {"headBranch", headBranch},
        {"baseBranch", baseBranch},
        {"url", url},
        {"isDraft", isDraft},
    };
}

nlohmann::json GitHubIssue::toJson() const {
    return {
        {"number", number},
        {"title", title},
        {"state", state},
        {"author", author},
        {"url", url},
        {"labels", labels},
    };
}

nlohmann::json GitHubWorkflowRun::toJson() const {
    return {
        {"id", id},
        {"name", name},
        {"status", status},
        {"conclusion", conclusion},
        {"branch", branch},
        {"url", url},
    };
}

GhCliGitHubService::GhCliGitHubService(const process::IProcessRunner& processRunner)
    : processRunner_(processRunner) {}

GitHubAuthState GhCliGitHubService::checkAuth(const std::filesystem::path& workspaceRoot) const {
    GitHubAuthState state;
    const auto ver = processRunner_.run({"gh", "--version"}, workspaceRoot);
    if (!ver.ok()) {
        state.ghInstalled = false;
        state.error = "GitHub CLI (gh) not found in PATH";
        return state;
    }
    state.ghInstalled = true;

    const auto status = processRunner_.run({"gh", "auth", "status"}, workspaceRoot);
    const std::string combined = status.stdOut + "\n" + status.stdErr;
    if (!status.ok()) {
        state.authenticated = false;
        state.error = trim(status.stdErr.empty() ? status.stdOut : status.stdErr);
        return state;
    }

    state.authenticated = true;
    std::smatch match;
    static const std::regex userRegex(R"(account\s+([A-Za-z0-9_\-]+))");
    if (std::regex_search(combined, match, userRegex)) {
        state.username = match[1].str();
    } else {
        const auto apiUser = processRunner_.run({"gh", "api", "user", "--jq", ".login"}, workspaceRoot);
        if (apiUser.ok()) {
            state.username = trim(apiUser.stdOut);
        }
    }
    return state;
}

GitHubActionResult GhCliGitHubService::loginWithToken(const std::string& token) const {
    if (trim(token).empty()) {
        return GitHubActionResult{false, {}, "GitHub personal access token is required"};
    }
    const auto res = processRunner_.run({"gh", "auth", "login", "--with-token"}, {}, token + "\n");
    return GitHubActionResult{res.ok(), res.stdOut, res.stdErr};
}

GitHubRepoInfo GhCliGitHubService::repoInfo(const std::filesystem::path& workspaceRoot) const {
    GitHubRepoInfo info;
    const auto res = processRunner_.run(
        {"gh", "repo", "view", "--json", "nameWithOwner,url,defaultBranchRef,isPrivate"},
        workspaceRoot);
    if (!res.ok()) {
        return info;
    }
    try {
        const auto parsed = nlohmann::json::parse(res.stdOut);
        info.available = true;
        info.nameWithOwner = parsed.value("nameWithOwner", "");
        info.url = parsed.value("url", "");
        info.isPrivate = parsed.value("isPrivate", false);
        if (parsed.contains("defaultBranchRef") && parsed["defaultBranchRef"].is_object()) {
            info.defaultBranch = parsed["defaultBranchRef"].value("name", "");
        }
    } catch (const nlohmann::json::exception&) {
    }
    return info;
}

std::vector<GitHubPullRequest> GhCliGitHubService::parsePullRequestsJson(const std::string& rawJson) {
    std::vector<GitHubPullRequest> prs;
    try {
        const auto arr = nlohmann::json::parse(rawJson);
        if (!arr.is_array()) {
            return prs;
        }
        for (const auto& item : arr) {
            GitHubPullRequest pr;
            pr.number = item.value("number", 0);
            pr.title = item.value("title", "");
            pr.state = item.value("state", "");
            pr.headBranch = item.value("headRefName", "");
            pr.baseBranch = item.value("baseRefName", "");
            pr.url = item.value("url", "");
            pr.isDraft = item.value("isDraft", false);
            if (item.contains("author") && item["author"].is_object()) {
                pr.author = item["author"].value("login", "");
            }
            prs.push_back(std::move(pr));
        }
    } catch (const nlohmann::json::exception&) {
    }
    return prs;
}

std::vector<GitHubIssue> GhCliGitHubService::parseIssuesJson(const std::string& rawJson) {
    std::vector<GitHubIssue> issues;
    try {
        const auto arr = nlohmann::json::parse(rawJson);
        if (!arr.is_array()) {
            return issues;
        }
        for (const auto& item : arr) {
            GitHubIssue issue;
            issue.number = item.value("number", 0);
            issue.title = item.value("title", "");
            issue.state = item.value("state", "");
            issue.url = item.value("url", "");
            if (item.contains("author") && item["author"].is_object()) {
                issue.author = item["author"].value("login", "");
            }
            if (item.contains("labels") && item["labels"].is_array()) {
                for (const auto& lbl : item["labels"]) {
                    if (lbl.is_object() && lbl.contains("name") && lbl["name"].is_string()) {
                        issue.labels.push_back(lbl["name"].get<std::string>());
                    }
                }
            }
            issues.push_back(std::move(issue));
        }
    } catch (const nlohmann::json::exception&) {
    }
    return issues;
}

std::vector<GitHubWorkflowRun> GhCliGitHubService::parseWorkflowRunsJson(const std::string& rawJson) {
    std::vector<GitHubWorkflowRun> runs;
    try {
        const auto arr = nlohmann::json::parse(rawJson);
        if (!arr.is_array()) {
            return runs;
        }
        for (const auto& item : arr) {
            GitHubWorkflowRun run;
            if (item.contains("databaseId")) {
                run.id = item["databaseId"].is_number()
                             ? std::to_string(item["databaseId"].get<long long>())
                             : item["databaseId"].dump();
            }
            run.name = item.value("name", "");
            run.status = item.value("status", "");
            run.conclusion = item.contains("conclusion") && item["conclusion"].is_string()
                                 ? item["conclusion"].get<std::string>()
                                 : "";
            run.branch = item.value("headBranch", "");
            run.url = item.value("url", "");
            runs.push_back(std::move(run));
        }
    } catch (const nlohmann::json::exception&) {
    }
    return runs;
}

std::vector<GitHubPullRequest> GhCliGitHubService::listPullRequests(
    const std::filesystem::path& workspaceRoot) const {
    const auto res = processRunner_.run(
        {"gh", "pr", "list", "--limit", "25", "--json",
         "number,title,state,author,headRefName,baseRefName,url,isDraft"},
        workspaceRoot);
    if (!res.ok()) {
        return {};
    }
    return parsePullRequestsJson(res.stdOut);
}

GitHubActionResult GhCliGitHubService::createPullRequest(
    const std::filesystem::path& workspaceRoot,
    const std::string& title,
    const std::string& body,
    const std::string& baseBranch,
    bool draft) const {
    if (trim(title).empty()) {
        return GitHubActionResult{false, {}, "Pull request title is required"};
    }
    std::vector<std::string> args = {"gh", "pr", "create", "--title", title, "--body", body};
    if (!baseBranch.empty()) {
        args.push_back("--base");
        args.push_back(baseBranch);
    }
    if (draft) {
        args.push_back("--draft");
    }
    const auto res = processRunner_.run(args, workspaceRoot);
    return GitHubActionResult{res.ok(), res.stdOut, res.stdErr};
}

GitHubActionResult GhCliGitHubService::checkoutPullRequest(
    const std::filesystem::path& workspaceRoot,
    int prNumber) const {
    const auto res = processRunner_.run(
        {"gh", "pr", "checkout", std::to_string(prNumber)},
        workspaceRoot);
    return GitHubActionResult{res.ok(), res.stdOut, res.stdErr};
}

std::vector<GitHubIssue> GhCliGitHubService::listIssues(
    const std::filesystem::path& workspaceRoot) const {
    const auto res = processRunner_.run(
        {"gh", "issue", "list", "--limit", "25", "--json", "number,title,state,author,url,labels"},
        workspaceRoot);
    if (!res.ok()) {
        return {};
    }
    return parseIssuesJson(res.stdOut);
}

GitHubActionResult GhCliGitHubService::createIssue(
    const std::filesystem::path& workspaceRoot,
    const std::string& title,
    const std::string& body) const {
    if (trim(title).empty()) {
        return GitHubActionResult{false, {}, "Issue title is required"};
    }
    const auto res = processRunner_.run(
        {"gh", "issue", "create", "--title", title, "--body", body},
        workspaceRoot);
    return GitHubActionResult{res.ok(), res.stdOut, res.stdErr};
}

std::vector<GitHubWorkflowRun> GhCliGitHubService::listWorkflowRuns(
    const std::filesystem::path& workspaceRoot) const {
    const auto res = processRunner_.run(
        {"gh", "run", "list", "--limit", "15", "--json",
         "databaseId,name,status,conclusion,headBranch,url"},
        workspaceRoot);
    if (!res.ok()) {
        return {};
    }
    return parseWorkflowRunsJson(res.stdOut);
}

}
