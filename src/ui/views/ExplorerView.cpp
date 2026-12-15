#include "synapse/ui/views/ExplorerView.hpp"
#include "synapse/core/editor/Document.hpp"

#include <algorithm>
#include <cctype>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

namespace {

std::string toLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

}

ExplorerView::ExplorerView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    const core::diff::AgentChangeReviewService& reviewService,
    const core::git::IGitService& gitService,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    std::function<void()> onFileOpened)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      reviewService_(reviewService),
      gitService_(gitService),
      boxes_(boxes),
      theme_(theme),
      onFileOpened_(std::move(onFileOpened)) {}

bool ExplorerView::matchesFilter(const core::filesystem::FileEntry& entry) const {
    if (filterText_.empty()) {
        return true;
    }
    const std::string needle = toLower(filterText_);
    if (toLower(entry.name).find(needle) != std::string::npos) {
        return true;
    }
    if (entry.isDirectory) {
        for (const auto& child : entry.children) {
            if (matchesFilter(child)) {
                return true;
            }
        }
    }
    return false;
}

bool ExplorerView::directoryHasPendingAgent(const std::filesystem::path& dirPath) const {
    const std::string prefix = dirPath.generic_string() + "/";
    for (const auto& pendingPath : reviewService_.pendingFiles()) {
        const std::string pStr = pendingPath.generic_string();
        if (pStr.rfind(prefix, 0) == 0) {
            return true;
        }
    }
    return false;
}

void ExplorerView::renderEntry(const core::filesystem::FileEntry& entry, int depth) {
    if (!matchesFilter(entry)) {
        return;
    }

    const auto& p = theme_.palette();
    const std::string key = entry.path.generic_string();

    if (entry.isDirectory) {
        const bool expanded = !filterText_.empty() || expandedDirs_.contains(key);
        const ImVec4* dirColor = nullptr;
        std::string badge;
        if (directoryHasPendingAgent(entry.path)) {
            dirColor = &p.agentPending;
            badge = "*";
        } else {
            const auto dirState = gitService_.directoryState(entry.path);
            if (dirState == core::git::GitFileState::Deleted) {
                dirColor = &p.gitDeleted;
            } else if (dirState == core::git::GitFileState::Modified) {
                dirColor = &p.gitModified;
            } else if (dirState == core::git::GitFileState::Created) {
                dirColor = &p.gitCreated;
            }
        }

        if (boxes_.boxTreeRow("##dir_" + key, depth, entry.name, "", true, expanded, false, dirColor, badge)) {
            if (expandedDirs_.contains(key)) {
                expandedDirs_.erase(key);
            } else {
                expandedDirs_.insert(key);
            }
        }
        if (expanded) {
            for (const auto& child : entry.children) {
                renderEntry(child, depth + 1);
            }
        }
        return;
    }

    const auto* active = editor_.activeDocument();
    const bool selected = active != nullptr && active->path() == entry.path;
    const std::string lang = core::editor::Document::detectLanguageId(entry.path);

    const ImVec4* statusColor = nullptr;
    std::string statusBadge;
    if (reviewService_.hasPendingReview(entry.path)) {
        statusColor = &p.agentPending;
        statusBadge = "AI";
    } else {
        switch (gitService_.fileState(entry.path)) {
            case core::git::GitFileState::Created:
                statusColor = &p.gitCreated;
                statusBadge = "A";
                break;
            case core::git::GitFileState::Modified:
                statusColor = &p.gitModified;
                statusBadge = "M";
                break;
            case core::git::GitFileState::Deleted:
                statusColor = &p.gitDeleted;
                statusBadge = "D";
                break;
            case core::git::GitFileState::Conflicted:
                statusColor = &p.gitDeleted;
                statusBadge = "!";
                break;
            case core::git::GitFileState::Unmodified:
            default:
                break;
        }
    }

    if (boxes_.boxTreeRow("##file_" + key, depth, entry.name, lang, false, false, selected, statusColor, statusBadge)) {
        if (editor_.openFile(entry.path) && onFileOpened_) {
            onFileOpened_();
        }
    }
}

void ExplorerView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##ExplorerBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const std::string currentRoot = workspace_.rootPath().generic_string();
    if (syncedRoot_ != currentRoot) {
        syncedRoot_ = currentRoot;
        expandedDirs_.clear();
        for (const auto& child : workspace_.fileTree().children) {
            if (child.isDirectory && (child.name == "src" || child.name == "include" || child.name == "app")) {
                expandedDirs_.insert(child.path.generic_string());
            }
        }
    }

    boxes_.boxHeaderBar(i18n_.translate("explorer.title"), workspace_.metadata().projectName);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    ImGui::BeginChild("##ExplorerFilterWrap", ImVec2(0.0f, 34.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(6.0f, 5.0f));
    ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - 6.0f, 40.0f));
    const std::string hint = i18n_.translate("explorer.filter_placeholder");
    ImGui::InputTextWithHint("##FileFilter", hint.c_str(), &filterText_);
    ImGui::EndChild();
    ImGui::PopStyleVar();

    const auto& p = theme_.palette();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 1.0f));
    ImGui::BeginChild("##ExplorerTreeScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    const auto& tree = workspace_.fileTree();
    if (tree.children.empty()) {
        ImGui::SetCursorPos(ImVec2(10.0f, 8.0f));
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("explorer.empty").c_str());
    } else {
        for (const auto& child : tree.children) {
            renderEntry(child, 0);
        }
        for (const auto& gitFile : gitService_.summary().files) {
            if (gitFile.effectiveState == core::git::GitFileState::Deleted) {
                if (filterText_.empty() ||
                    toLower(gitFile.relativePath).find(toLower(filterText_)) != std::string::npos) {
                    boxes_.boxTreeRow(
                        "##del_" + gitFile.relativePath,
                        0,
                        gitFile.relativePath,
                        core::editor::Document::detectLanguageId(gitFile.absolutePath),
                        false,
                        false,
                        false,
                        &p.gitDeleted,
                        "D");
                }
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    boxes_.endBox();
}

}
