#pragma once

#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/diff/LineDiffEngine.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/git/IGitService.hpp"
#include "synapse/core/github/IGitHubService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace synapse::ui::views {

class SourceControlView final : public IView {
public:
    SourceControlView(
        core::i18n::ILocalizationService& i18n,
        const core::filesystem::IFileSystem& fileSystem,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        core::diff::AgentChangeReviewService& reviewService,
        core::git::IGitService& gitService,
        core::github::IGitHubService& githubService,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme,
        std::function<void()> onFileOpened = {},
        std::function<void(const std::string&, const std::filesystem::path&, core::git::GitFileState)> onOpenGitDiff = {});

    void refreshAll();
    void invalidateDiffCache();
    void render(const ImVec2& size) override;

private:
    struct CachedInlineDiff {
        core::diff::LineDiffDocument diff;
        std::size_t addedLines{0};
        std::size_t removedLines{0};
    };

    void refreshGitHub();
    const CachedInlineDiff& inlineDiffFor(const core::git::GitFileStatus& file, const std::filesystem::path& root);
    void renderInlineDiffPreview(const core::git::GitFileStatus& file, const std::filesystem::path& root);

    core::i18n::ILocalizationService& i18n_;
    const core::filesystem::IFileSystem& fileSystem_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    core::diff::AgentChangeReviewService& reviewService_;
    core::git::IGitService& gitService_;
    core::github::IGitHubService& githubService_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::function<void()> onFileOpened_;
    std::function<void(const std::string&, const std::filesystem::path&, core::git::GitFileState)> onOpenGitDiff_;

    std::unordered_set<std::string> expandedDiffFiles_;
    std::unordered_map<std::string, CachedInlineDiff> inlineDiffCache_;

    bool githubOpen_{true};
    bool agentOpen_{true};
    bool changesOpen_{true};
    bool branchesOpen_{false};
    bool prsOpen_{false};
    bool issuesOpen_{false};
    bool actionsOpen_{false};
    bool showNewPrForm_{false};
    bool showNewIssueForm_{false};

    std::string syncedRoot_;
    std::string feedback_;
    bool feedbackOk_{true};

    std::string tokenInput_;
    std::string commitMessage_;
    std::string newBranchName_;
    std::string prTitle_;
    std::string prBody_;
    std::string issueTitle_;
    std::string issueBody_;

    core::github::GitHubAuthState authState_;
    core::github::GitHubRepoInfo repoInfo_;
    std::vector<core::git::GitBranchInfo> branches_;
    std::vector<core::github::GitHubPullRequest> pullRequests_;
    std::vector<core::github::GitHubIssue> issues_;
    std::vector<core::github::GitHubWorkflowRun> workflowRuns_;
};

}
