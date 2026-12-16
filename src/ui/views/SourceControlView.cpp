#include "synapse/ui/views/SourceControlView.hpp"

#include <algorithm>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

SourceControlView::SourceControlView(
    core::i18n::ILocalizationService& i18n,
    const core::filesystem::IFileSystem& fileSystem,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    core::diff::AgentChangeReviewService& reviewService,
    core::git::IGitService& gitService,
    core::github::IGitHubService& githubService,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    std::function<void()> onFileOpened,
    std::function<void(const std::string&, const std::filesystem::path&, core::git::GitFileState)> onOpenGitDiff)
    : i18n_(i18n),
      fileSystem_(fileSystem),
      workspace_(workspace),
      editor_(editor),
      reviewService_(reviewService),
      gitService_(gitService),
      githubService_(githubService),
      boxes_(boxes),
      theme_(theme),
      onFileOpened_(std::move(onFileOpened)),
      onOpenGitDiff_(std::move(onOpenGitDiff)) {}

void SourceControlView::invalidateDiffCache() {
    inlineDiffCache_.clear();
}

const SourceControlView::CachedInlineDiff& SourceControlView::inlineDiffFor(
    const core::git::GitFileStatus& file,
    const std::filesystem::path& root) {
    auto it = inlineDiffCache_.find(file.relativePath);
    if (it != inlineDiffCache_.end()) {
        return it->second;
    }

    std::string oldText;
    if (file.effectiveState != core::git::GitFileState::Created) {
        oldText = gitService_.fileContentAtHead(root, file.relativePath).value_or("");
    }
    std::string newText;
    if (file.effectiveState != core::git::GitFileState::Deleted) {
        newText = fileSystem_.readText(file.absolutePath).value_or("");
    }

    CachedInlineDiff cached;
    cached.diff = core::diff::LineDiffEngine::compute(oldText, newText);
    for (const auto& line : cached.diff.lines) {
        if (line.kind == core::diff::DiffLineKind::Added) {
            ++cached.addedLines;
        } else if (line.kind == core::diff::DiffLineKind::Removed) {
            ++cached.removedLines;
        }
    }
    return inlineDiffCache_.emplace(file.relativePath, std::move(cached)).first->second;
}

void SourceControlView::renderInlineDiffPreview(
    const core::git::GitFileStatus& file,
    const std::filesystem::path& root) {
    const auto& p = theme_.palette();
    const auto& cached = inlineDiffFor(file, root);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.canvasBg);
    ImGui::PushStyleColor(ImGuiCol_Border, p.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 4.0f));

    std::vector<std::size_t> visibleIndices;
    const auto& lines = cached.diff.lines;
    std::vector<bool> keep(lines.size(), false);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].kind != core::diff::DiffLineKind::Context) {
            const std::size_t start = i > 1 ? i - 1 : 0;
            const std::size_t end = std::min(lines.size() - 1, i + 1);
            for (std::size_t k = start; k <= end; ++k) {
                keep[k] = true;
            }
        }
    }
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (keep[i]) {
            visibleIndices.push_back(i);
            if (visibleIndices.size() >= 80) {
                break;
            }
        }
    }

    const float lineH = ImGui::GetTextLineHeight() + 2.0f;
    const float desiredH = std::clamp(28.0f + static_cast<float>(std::max<std::size_t>(visibleIndices.size(), 1)) * lineH, 54.0f, 210.0f);

    if (ImGui::BeginChild(
            ("##gdiff_inline_" + file.relativePath).c_str(),
            ImVec2(0.0f, desiredH),
            ImGuiChildFlags_Borders,
            ImGuiWindowFlags_HorizontalScrollbar)) {
        ImGui::TextColored(p.gitCreated, "+%zu", cached.addedLines);
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::TextColored(p.gitDeleted, "-%zu", cached.removedLines);
        if (onOpenGitDiff_) {
            ImGui::SameLine(0.0f, 10.0f);
            if (boxes_.boxButton(i18n_.translate("git.view_diff") + "##OpenFull_" + file.relativePath, ImVec2(0.0f, 19.0f))) {
                onOpenGitDiff_(file.relativePath, file.absolutePath, file.effectiveState);
            }
        }
        ImGui::Separator();

        if (visibleIndices.empty()) {
            ImGui::TextColored(p.textMuted, "%s", i18n_.translate("git.no_diff_changes").c_str());
        } else {
            if (theme_.codeFont() != nullptr) {
                ImGui::PushFont(theme_.codeFont());
            }
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const float boxW = std::max(ImGui::GetContentRegionAvail().x, 220.0f);
            std::size_t prevIdx = visibleIndices.front();
            for (std::size_t idx : visibleIndices) {
                if (idx > prevIdx + 1) {
                    ImGui::TextColored(p.textMuted, "  ...");
                }
                prevIdx = idx;
                const auto& line = lines[idx];
                const ImVec2 rowPos = ImGui::GetCursorScreenPos();
                const ImVec2 rowMax(rowPos.x + boxW, rowPos.y + lineH);

                if (line.kind == core::diff::DiffLineKind::Removed) {
                    draw->AddRectFilled(rowPos, rowMax, ImGui::GetColorU32(p.diffRemovedBg));
                } else if (line.kind == core::diff::DiffLineKind::Added) {
                    draw->AddRectFilled(rowPos, rowMax, ImGui::GetColorU32(p.diffAddedBg));
                }

                const char prefix = line.kind == core::diff::DiffLineKind::Removed
                                        ? '-'
                                        : (line.kind == core::diff::DiffLineKind::Added ? '+' : ' ');
                const ImVec4 textCol = line.kind == core::diff::DiffLineKind::Removed
                                           ? p.gitDeleted
                                           : (line.kind == core::diff::DiffLineKind::Added ? p.gitCreated : p.textMuted);
                ImGui::TextColored(textCol, "%c %s", prefix, line.text.c_str());
            }
            if (theme_.codeFont() != nullptr) {
                ImGui::PopFont();
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::Spacing();
}

void SourceControlView::refreshAll() {
    const auto root = workspace_.rootPath();
    if (root.empty()) {
        return;
    }
    gitService_.refresh(root);
    invalidateDiffCache();
    branches_ = gitService_.listBranches(root);
    refreshGitHub();
}

void SourceControlView::refreshGitHub() {
    const auto root = workspace_.rootPath();
    if (root.empty()) {
        return;
    }
    authState_ = githubService_.checkAuth(root);
    if (authState_.authenticated) {
        repoInfo_ = githubService_.repoInfo(root);
        if (repoInfo_.available) {
            pullRequests_ = githubService_.listPullRequests(root);
            issues_ = githubService_.listIssues(root);
            workflowRuns_ = githubService_.listWorkflowRuns(root);
        } else {
            pullRequests_.clear();
            issues_.clear();
            workflowRuns_.clear();
        }
    } else {
        repoInfo_ = {};
        pullRequests_.clear();
        issues_.clear();
        workflowRuns_.clear();
    }
}

void SourceControlView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##SourceControlBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const std::string rootStr = workspace_.rootPath().generic_string();
    if (syncedRoot_ != rootStr && !rootStr.empty()) {
        syncedRoot_ = rootStr;
        refreshAll();
    }

    const auto& p = theme_.palette();
    const auto& gitSum = gitService_.summary();
    boxes_.boxHeaderBar(
        i18n_.translate("git.title"),
        gitSum.isRepo ? "" : i18n_.translate("git.not_repo"));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    if (ImGui::BeginChild("##SourceControlScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None)) {
        const auto root = workspace_.rootPath();

        if (boxes_.boxCollapsibleSection("##SecGitHub", i18n_.translate("github.section"), githubOpen_)) {
            if (boxes_.beginSubBox("##GitHubBox")) {
                if (authState_.authenticated) {
                    boxes_.boxKeyValueRow(i18n_.translate("github.account"), authState_.username);
                    ImGui::Spacing();
                    const float btnW = std::max((ImGui::GetContentRegionAvail().x - 12.0f) * 0.25f, 44.0f);
                    if (boxes_.boxButton(i18n_.translate("git.fetch") + "##GhFetch", ImVec2(btnW, 22.0f))) {
                        const auto r = gitService_.fetch(root);
                        feedbackOk_ = r.ok;
                        feedback_ = r.ok ? i18n_.translate("git.synced") : r.error;
                    }
                    ImGui::SameLine(0.0f, 4.0f);
                    if (boxes_.boxButton(i18n_.translate("git.pull") + "##GhPull", ImVec2(btnW, 22.0f))) {
                        const auto r = gitService_.pull(root);
                        feedbackOk_ = r.ok;
                        feedback_ = r.ok ? i18n_.translate("git.synced") : r.error;
                    }
                    ImGui::SameLine(0.0f, 4.0f);
                    if (boxes_.boxButton(i18n_.translate("git.push") + "##GhPush", ImVec2(btnW, 22.0f))) {
                        const auto r = gitService_.push(root, true);
                        feedbackOk_ = r.ok;
                        feedback_ = r.ok ? i18n_.translate("git.pushed") : r.error;
                    }
                    ImGui::SameLine(0.0f, 4.0f);
                    if (boxes_.boxButton(i18n_.translate("git.refresh") + "##GhRef", ImVec2(btnW, 22.0f))) {
                        refreshAll();
                    }
                } else {
                    ImGui::TextColored(p.textMuted, "%s", i18n_.translate("github.disconnected").c_str());
                    ImGui::SetNextItemWidth(-1.0f);
                    const std::string tokenHint = i18n_.translate("github.token_placeholder");
                    ImGui::InputTextWithHint(
                        "##GhToken",
                        tokenHint.c_str(),
                        &tokenInput_,
                        ImGuiInputTextFlags_Password);
                    if (boxes_.boxButton(i18n_.translate("github.connect") + "##GhConnect", ImVec2(-1.0f, 24.0f), true,
                                         tokenInput_.empty())) {
                        const auto res = githubService_.loginWithToken(tokenInput_);
                        feedbackOk_ = res.ok;
                        feedback_ = res.ok ? i18n_.translate("github.connected") : res.error;
                        tokenInput_.clear();
                        refreshGitHub();
                    }
                }
            }
            boxes_.endSubBox();
            ImGui::Spacing();
        }

        const auto pendingAgentFiles = reviewService_.pendingFiles();
        if (!pendingAgentFiles.empty()) {
            const std::string secTitle =
                i18n_.translate("review.pending_section") + " (" + std::to_string(pendingAgentFiles.size()) + ")";
            if (boxes_.boxCollapsibleSection("##SecAgentPending", secTitle, agentOpen_)) {
                for (std::size_t i = 0; i < pendingAgentFiles.size(); ++i) {
                    std::error_code ec;
                    const auto rel = std::filesystem::relative(pendingAgentFiles[i], root, ec);
                    const std::string display = ec ? pendingAgentFiles[i].filename().string() : rel.generic_string();
                    if (boxes_.boxListRow(
                            "##apend_" + std::to_string(i),
                            display,
                            "AI",
                            false,
                            &p.agentPending)) {
                        if (editor_.openFile(pendingAgentFiles[i]) && onFileOpened_) {
                            onFileOpened_();
                        }
                    }
                }
                ImGui::Spacing();
            }
        }

        const std::string changesTitle =
            i18n_.translate("git.changes") + " (" + std::to_string(gitSum.files.size()) + ")";
        if (boxes_.boxCollapsibleSection("##SecGitChanges", changesTitle, changesOpen_)) {
            if (gitSum.isRepo) {
                ImGui::SetNextItemWidth(-1.0f);
                const std::string msgHint = i18n_.translate("git.commit_placeholder");
                ImGui::InputTextWithHint("##GitCommitMsg", msgHint.c_str(), &commitMessage_);

                const float halfW = std::max((ImGui::GetContentRegionAvail().x - 4.0f) * 0.5f, 60.0f);
                if (boxes_.boxButton(i18n_.translate("git.commit") + "##GitCommitBtn", ImVec2(halfW, 24.0f), true,
                                     commitMessage_.empty())) {
                    const auto res = gitService_.commit(root, commitMessage_);
                    feedbackOk_ = res.ok;
                    feedback_ = res.ok ? i18n_.translate("git.committed") : res.error;
                    if (res.ok) {
                        commitMessage_.clear();
                    }
                }
                ImGui::SameLine(0.0f, 4.0f);
                if (boxes_.boxButton(i18n_.translate("git.stage_all") + "##GitStageAll", ImVec2(halfW, 24.0f), false,
                                     gitSum.files.empty())) {
                    gitService_.stageAll(root);
                }

                ImGui::Spacing();
                if (gitSum.files.empty()) {
                    ImGui::TextColored(p.textMuted, "  %s", i18n_.translate("git.clean").c_str());
                } else {
                    const auto filesCopy = gitSum.files;
                    for (std::size_t i = 0; i < filesCopy.size(); ++i) {
                        const auto& f = filesCopy[i];
                        const ImVec4* col = &p.textSecondary;
                        std::string codeTag = "M";
                        switch (f.effectiveState) {
                            case core::git::GitFileState::Created:
                                col = &p.gitCreated;
                                codeTag = "A";
                                break;
                            case core::git::GitFileState::Modified:
                                col = &p.gitModified;
                                codeTag = "M";
                                break;
                            case core::git::GitFileState::Deleted:
                                col = &p.gitDeleted;
                                codeTag = "D";
                                break;
                            case core::git::GitFileState::Conflicted:
                                col = &p.gitDeleted;
                                codeTag = "!";
                                break;
                            case core::git::GitFileState::Unmodified:
                            default:
                                break;
                        }

                        const float availW = ImGui::GetContentRegionAvail().x;
                        const bool isExpanded = expandedDiffFiles_.contains(f.relativePath);
                        if (boxes_.boxButton(
                                std::string(isExpanded ? "v" : ">") + "##ExpDiff_" + std::to_string(i),
                                ImVec2(20.0f, 22.0f),
                                isExpanded)) {
                            if (isExpanded) {
                                expandedDiffFiles_.erase(f.relativePath);
                            } else {
                                expandedDiffFiles_.insert(f.relativePath);
                                inlineDiffCache_.erase(f.relativePath);
                            }
                        }
                        ImGui::SameLine(0.0f, 2.0f);

                        const float actionsW = onOpenGitDiff_ ? 94.0f : 70.0f;
                        ImGui::BeginChild(
                            ("##grow_" + std::to_string(i)).c_str(),
                            ImVec2(std::max(availW - actionsW, 70.0f), 23.0f),
                            ImGuiChildFlags_None,
                            ImGuiWindowFlags_NoScrollbar);
                        if (boxes_.boxListRow(
                                "##gfile_" + std::to_string(i),
                                f.relativePath,
                                f.staged ? (codeTag + "*") : codeTag,
                                false,
                                col)) {
                            if (f.effectiveState == core::git::GitFileState::Deleted) {
                                if (onOpenGitDiff_) {
                                    onOpenGitDiff_(f.relativePath, f.absolutePath, f.effectiveState);
                                }
                            } else if (editor_.openFile(f.absolutePath) && onFileOpened_) {
                                onFileOpened_();
                            }
                        }
                        ImGui::EndChild();

                        if (onOpenGitDiff_) {
                            ImGui::SameLine(0.0f, 2.0f);
                            if (boxes_.boxButton("D##OpenDiff_" + std::to_string(i), ImVec2(22.0f, 22.0f))) {
                                onOpenGitDiff_(f.relativePath, f.absolutePath, f.effectiveState);
                            }
                            if (ImGui::IsItemHovered()) {
                                ImGui::SetTooltip("%s", i18n_.translate("git.view_diff").c_str());
                            }
                        }
                        ImGui::SameLine(0.0f, 2.0f);
                        if (f.staged) {
                            if (boxes_.boxButton("-##Unstg_" + std::to_string(i), ImVec2(22.0f, 22.0f))) {
                                gitService_.unstageFile(root, f.relativePath);
                                inlineDiffCache_.erase(f.relativePath);
                            }
                        } else {
                            if (boxes_.boxButton("+##Stg_" + std::to_string(i), ImVec2(22.0f, 22.0f))) {
                                gitService_.stageFile(root, f.relativePath);
                                inlineDiffCache_.erase(f.relativePath);
                            }
                        }
                        ImGui::SameLine(0.0f, 2.0f);
                        if (boxes_.boxButton("x##Disc_" + std::to_string(i), ImVec2(22.0f, 22.0f), false,
                                             f.effectiveState == core::git::GitFileState::Created && !f.staged)) {
                            gitService_.discardFile(root, f.relativePath);
                            inlineDiffCache_.erase(f.relativePath);
                            editor_.reloadFile(f.absolutePath);
                        }

                        if (expandedDiffFiles_.contains(f.relativePath)) {
                            renderInlineDiffPreview(f, root);
                        }
                    }
                }
            }
            ImGui::Spacing();
        }

        if (gitSum.isRepo &&
            boxes_.boxCollapsibleSection(
                "##SecBranches",
                i18n_.translate("git.branches") + " (" + std::to_string(branches_.size()) + ")",
                branchesOpen_)) {
            const float inputW = std::max(ImGui::GetContentRegionAvail().x - 32.0f, 80.0f);
            ImGui::SetNextItemWidth(inputW);
            const std::string brHint = i18n_.translate("git.new_branch_placeholder");
            ImGui::InputTextWithHint("##NewBranchInput", brHint.c_str(), &newBranchName_);
            ImGui::SameLine(0.0f, 4.0f);
            if (boxes_.boxButton("+##CreateBr", ImVec2(26.0f, 22.0f), false, newBranchName_.empty())) {
                const auto res = gitService_.createBranch(root, newBranchName_);
                feedbackOk_ = res.ok;
                feedback_ = res.ok ? newBranchName_ : res.error;
                if (res.ok) {
                    newBranchName_.clear();
                    branches_ = gitService_.listBranches(root);
                }
            }
            for (std::size_t i = 0; i < branches_.size(); ++i) {
                const auto& b = branches_[i];
                if (boxes_.boxListRow(
                        "##br_" + std::to_string(i),
                        b.name,
                        b.isCurrent ? "*" : "",
                        b.isCurrent)) {
                    if (!b.isCurrent) {
                        const auto res = gitService_.checkoutBranch(root, b.name);
                        feedbackOk_ = res.ok;
                        feedback_ = res.ok ? b.name : res.error;
                        branches_ = gitService_.listBranches(root);
                    }
                }
            }
            ImGui::Spacing();
        }

        if (authState_.authenticated && repoInfo_.available) {
            const std::string prsTitle =
                i18n_.translate("github.prs") + " (" + std::to_string(pullRequests_.size()) + ")";
            if (boxes_.boxCollapsibleSection("##SecPrs", prsTitle, prsOpen_)) {
                if (boxes_.boxButton(i18n_.translate("github.new_pr") + "##ToggleNewPr", ImVec2(-1.0f, 22.0f), showNewPrForm_)) {
                    showNewPrForm_ = !showNewPrForm_;
                    if (showNewPrForm_ && prBody_.empty()) {
                        const auto tpl = fileSystem_.readText(root / ".github" / "pull_request_template.md");
                        if (tpl.has_value()) {
                            prBody_ = *tpl;
                        }
                    }
                }
                if (showNewPrForm_ && boxes_.beginSubBox("##NewPrForm")) {
                    ImGui::SetNextItemWidth(-1.0f);
                    const std::string titleHint = i18n_.translate("github.title_placeholder");
                    ImGui::InputTextWithHint("##PrTitle", titleHint.c_str(), &prTitle_);
                    ImGui::InputTextMultiline("##PrBody", &prBody_, ImVec2(-1.0f, 70.0f));
                    if (boxes_.boxButton(i18n_.translate("github.create") + "##CreatePrBtn", ImVec2(-1.0f, 24.0f), true,
                                         prTitle_.empty())) {
                        const auto res = githubService_.createPullRequest(root, prTitle_, prBody_);
                        feedbackOk_ = res.ok;
                        feedback_ = res.ok ? res.output : res.error;
                        if (res.ok) {
                            prTitle_.clear();
                            prBody_.clear();
                            showNewPrForm_ = false;
                            pullRequests_ = githubService_.listPullRequests(root);
                        }
                    }
                    boxes_.endSubBox();
                }

                for (std::size_t i = 0; i < pullRequests_.size(); ++i) {
                    const auto& pr = pullRequests_[i];
                    const std::string label = "#" + std::to_string(pr.number) + " " + pr.title;
                    if (boxes_.boxListRow("##pr_" + std::to_string(i), label, pr.headBranch, false)) {
                        const auto res = githubService_.checkoutPullRequest(root, pr.number);
                        feedbackOk_ = res.ok;
                        feedback_ = res.ok ? pr.headBranch : res.error;
                        gitService_.refresh(root);
                        branches_ = gitService_.listBranches(root);
                    }
                }
                ImGui::Spacing();
            }

            const std::string issuesTitle =
                i18n_.translate("github.issues") + " (" + std::to_string(issues_.size()) + ")";
            if (boxes_.boxCollapsibleSection("##SecIssues", issuesTitle, issuesOpen_)) {
                if (boxes_.boxButton(i18n_.translate("github.new_issue") + "##ToggleNewIssue", ImVec2(-1.0f, 22.0f), showNewIssueForm_)) {
                    showNewIssueForm_ = !showNewIssueForm_;
                }
                if (showNewIssueForm_ && boxes_.beginSubBox("##NewIssueForm")) {
                    ImGui::SetNextItemWidth(-1.0f);
                    const std::string titleHint = i18n_.translate("github.title_placeholder");
                    ImGui::InputTextWithHint("##IssueTitle", titleHint.c_str(), &issueTitle_);
                    ImGui::InputTextMultiline("##IssueBody", &issueBody_, ImVec2(-1.0f, 60.0f));
                    if (boxes_.boxButton(i18n_.translate("github.create") + "##CreateIssueBtn", ImVec2(-1.0f, 24.0f), true,
                                         issueTitle_.empty())) {
                        const auto res = githubService_.createIssue(root, issueTitle_, issueBody_);
                        feedbackOk_ = res.ok;
                        feedback_ = res.ok ? res.output : res.error;
                        if (res.ok) {
                            issueTitle_.clear();
                            issueBody_.clear();
                            showNewIssueForm_ = false;
                            issues_ = githubService_.listIssues(root);
                        }
                    }
                    boxes_.endSubBox();
                }

                for (std::size_t i = 0; i < issues_.size(); ++i) {
                    const auto& issue = issues_[i];
                    const std::string label = "#" + std::to_string(issue.number) + " " + issue.title;
                    boxes_.boxListRow("##iss_" + std::to_string(i), label, issue.author, false);
                }
                ImGui::Spacing();
            }

            const std::string actionsTitle =
                i18n_.translate("github.actions") + " (" + std::to_string(workflowRuns_.size()) + ")";
            if (boxes_.boxCollapsibleSection("##SecActions", actionsTitle, actionsOpen_)) {
                for (std::size_t i = 0; i < workflowRuns_.size(); ++i) {
                    const auto& run = workflowRuns_[i];
                    const std::string stateStr = run.conclusion.empty() ? run.status : run.conclusion;
                    const ImVec4* col = &p.textSecondary;
                    if (stateStr == "success") {
                        col = &p.gitCreated;
                    } else if (stateStr == "failure") {
                        col = &p.gitDeleted;
                    } else if (stateStr == "in_progress" || stateStr == "queued") {
                        col = &p.gitModified;
                    }
                    boxes_.boxListRow("##run_" + std::to_string(i), run.name, stateStr, false, col);
                }
                ImGui::Spacing();
            }
        }

        if (!feedback_.empty()) {
            ImGui::Separator();
            ImGui::TextColored(feedbackOk_ ? p.textSecondary : p.statusError, "%s", feedback_.c_str());
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    boxes_.endBox();
}

}
