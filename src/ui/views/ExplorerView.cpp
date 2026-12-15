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

std::string displayRelativeOrFull(
    const std::filesystem::path& base,
    const std::filesystem::path& target) {
    if (target.empty()) {
        return ".";
    }
    std::error_code ec;
    const auto rel = std::filesystem::relative(target, base, ec);
    if (!ec && !rel.empty() && rel.generic_string().rfind("..", 0) != 0) {
        return rel.generic_string();
    }
    return target.generic_string();
}

}

ExplorerView::ExplorerView(
    core::i18n::ILocalizationService& i18n,
    const core::filesystem::IFileSystem& fileSystem,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    const core::diff::AgentChangeReviewService& reviewService,
    const core::git::IGitService& gitService,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    std::function<void()> onFileOpened)
    : i18n_(i18n),
      fileSystem_(fileSystem),
      workspace_(workspace),
      editor_(editor),
      reviewService_(reviewService),
      gitService_(gitService),
      boxes_(boxes),
      theme_(theme),
      onFileOpened_(std::move(onFileOpened)) {}

void ExplorerView::syncConfigRootInput() {
    syncedProjectRoot_ = workspace_.projectRoot().generic_string();
    configRootInput_ = displayRelativeOrFull(workspace_.rootPath(), workspace_.projectRoot());
}

void ExplorerView::invalidateCache() {
    dirCache_.clear();
    if (!browseRoot_.empty() && !fileSystem_.isDirectory(browseRoot_)) {
        browseRoot_ = workspace_.rootPath();
        watchListDirty_ = true;
    }
    std::vector<std::string> missing;
    for (const auto& dirPath : expandedDirs_) {
        if (!fileSystem_.isDirectory(dirPath)) {
            missing.push_back(dirPath);
        }
    }
    for (const auto& dirPath : missing) {
        expandedDirs_.erase(dirPath);
        watchListDirty_ = true;
    }
}

std::vector<std::filesystem::path> ExplorerView::watchedDirectories() const {
    std::vector<std::filesystem::path> dirs;
    if (!browseRoot_.empty()) {
        dirs.push_back(browseRoot_);
    }
    if (!workspace_.rootPath().empty() && workspace_.rootPath() != browseRoot_) {
        dirs.push_back(workspace_.rootPath());
    }
    for (const auto& dir : expandedDirs_) {
        dirs.emplace_back(dir);
    }
    return dirs;
}

bool ExplorerView::consumeWatchListDirty() noexcept {
    const bool dirty = watchListDirty_;
    watchListDirty_ = false;
    return dirty;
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

const std::vector<core::filesystem::FileEntry>& ExplorerView::entriesFor(const std::filesystem::path& dir) {
    const std::string key = dir.generic_string();
    auto it = dirCache_.find(key);
    if (it == dirCache_.end()) {
        it = dirCache_.emplace(key, fileSystem_.listDirectory(dir, true)).first;
    }
    return it->second;
}

void ExplorerView::renderDirectoryChildren(const std::filesystem::path& dir, int depth) {
    const auto& p = theme_.palette();
    const auto entries = entriesFor(dir);

    for (const auto& entry : entries) {
        const std::string key = entry.path.generic_string();
        if (entry.isDirectory) {
            const bool expanded = expandedDirs_.contains(key);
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
                if (expanded) {
                    expandedDirs_.erase(key);
                } else {
                    expandedDirs_.insert(key);
                }
                watchListDirty_ = true;
            }
            if (expandedDirs_.contains(key)) {
                renderDirectoryChildren(entry.path, depth + 1);
            }
            continue;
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
}

void ExplorerView::renderFilteredMatches(
    const std::filesystem::path& dir,
    int depth,
    std::size_t& renderedCount) {
    constexpr std::size_t kMaxFilteredRows = 200;
    if (depth > 16 || renderedCount >= kMaxFilteredRows) {
        return;
    }

    const std::string needle = toLower(filterText_);
    const auto& p = theme_.palette();
    const auto entries = entriesFor(dir);

    for (const auto& entry : entries) {
        if (renderedCount >= kMaxFilteredRows) {
            return;
        }
        if (entry.isDirectory) {
            if (entry.name == "_deps" || entry.name == "node_modules") {
                continue;
            }
            renderFilteredMatches(entry.path, depth + 1, renderedCount);
            continue;
        }
        std::error_code ec;
        const auto rel = std::filesystem::relative(entry.path, browseRoot_, ec);
        const std::string displayName = ec ? entry.name : rel.generic_string();
        if (toLower(displayName).find(needle) == std::string::npos) {
            continue;
        }

        ++renderedCount;
        const auto* active = editor_.activeDocument();
        const bool selected = active != nullptr && active->path() == entry.path;
        const std::string lang = core::editor::Document::detectLanguageId(entry.path);
        const ImVec4* statusColor = nullptr;
        std::string statusBadge;
        if (reviewService_.hasPendingReview(entry.path)) {
            statusColor = &p.agentPending;
            statusBadge = "AI";
        } else {
            const auto st = gitService_.fileState(entry.path);
            if (st == core::git::GitFileState::Created) {
                statusColor = &p.gitCreated;
                statusBadge = "A";
            } else if (st == core::git::GitFileState::Modified) {
                statusColor = &p.gitModified;
                statusBadge = "M";
            } else if (st == core::git::GitFileState::Deleted) {
                statusColor = &p.gitDeleted;
                statusBadge = "D";
            }
        }

        if (boxes_.boxTreeRow(
                "##flt_" + entry.path.generic_string(),
                0,
                displayName,
                lang,
                false,
                false,
                selected,
                statusColor,
                statusBadge)) {
            if (editor_.openFile(entry.path) && onFileOpened_) {
                onFileOpened_();
            }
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
        browseRoot_ = workspace_.rootPath();
        dirCache_.clear();
        expandedDirs_.clear();
        for (const auto& child : entriesFor(browseRoot_)) {
            if (child.isDirectory && (child.name == "src" || child.name == "include" || child.name == "app")) {
                expandedDirs_.insert(child.path.generic_string());
            }
        }
        syncConfigRootInput();
        watchListDirty_ = true;
    }
    if (syncedProjectRoot_ != workspace_.projectRoot().generic_string()) {
        syncConfigRootInput();
    }

    const std::string headerDir = browseRoot_.filename().empty()
                                      ? browseRoot_.generic_string()
                                      : browseRoot_.filename().string();
    boxes_.boxHeaderBar(i18n_.translate("explorer.title"), headerDir);

    const auto& p = theme_.palette();
    const bool atWorkspaceRoot = (browseRoot_ == workspace_.rootPath());
    const bool hasParent = browseRoot_.has_parent_path() && browseRoot_.parent_path() != browseRoot_;

    ImGui::BeginChild("##ExplorerNavWrap", ImVec2(0.0f, 92.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(6.0f, 5.0f));
    if (boxes_.boxButton("..##NavParent", ImVec2(32.0f, 22.0f), false, !hasParent)) {
        const auto prevDir = browseRoot_;
        browseRoot_ = browseRoot_.parent_path();
        expandedDirs_.insert(prevDir.generic_string());
        dirCache_.clear();
        watchListDirty_ = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", i18n_.translate("explorer.parent_tooltip").c_str());
    }

    if (!atWorkspaceRoot) {
        ImGui::SameLine(0.0f, 4.0f);
        if (boxes_.boxButton(i18n_.translate("explorer.return_workspace") + "##NavHome", ImVec2(0.0f, 22.0f), true)) {
            browseRoot_ = workspace_.rootPath();
            dirCache_.clear();
            watchListDirty_ = true;
        }
    }

    ImGui::SameLine(0.0f, 6.0f);
    ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - 6.0f, 40.0f));
    const std::string hint = i18n_.translate("explorer.filter_placeholder");
    ImGui::InputTextWithHint("##FileFilter", hint.c_str(), &filterText_);

    ImGui::SetCursorPos(ImVec2(6.0f, 34.0f));
    ImGui::TextColored(p.textMuted, "%s", i18n_.translate("explorer.config_root_label").c_str());

    const auto& discovered = workspace_.discoveredProjectRoots();
    const bool hasMultiple = discovered.size() > 1;
    const float pickerBtnW = hasMultiple ? 26.0f : 0.0f;

    ImGui::SetCursorPos(ImVec2(6.0f, 52.0f));
    ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - 6.0f - pickerBtnW - (hasMultiple ? 4.0f : 0.0f), 60.0f));
    const std::string cfgHint = i18n_.translate("explorer.config_root_placeholder");
    if (ImGui::InputTextWithHint(
            "##ConfigRootInput",
            cfgHint.c_str(),
            &configRootInput_,
            ImGuiInputTextFlags_EnterReturnsTrue)) {
        workspace_.setProjectRoot(configRootInput_);
        syncConfigRootInput();
    }
    if (hasMultiple) {
        ImGui::SameLine(0.0f, 4.0f);
        if (boxes_.boxButton("v##PickCfgRoot", ImVec2(pickerBtnW, 22.0f))) {
            ImGui::OpenPopup("##DiscoveredRootsPopup");
        }
        if (ImGui::BeginPopup("##DiscoveredRootsPopup")) {
            for (const auto& candidate : discovered) {
                const std::string rel = displayRelativeOrFull(workspace_.rootPath(), candidate);
                const bool isActive = (candidate == workspace_.projectRoot());
                if (ImGui::MenuItem(rel.c_str(), nullptr, isActive)) {
                    workspace_.setProjectRoot(rel);
                    syncConfigRootInput();
                }
            }
            ImGui::EndPopup();
        }
    }

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 navPos = ImGui::GetWindowPos();
    draw->AddLine(
        ImVec2(navPos.x, navPos.y + 91.0f),
        ImVec2(navPos.x + ImGui::GetWindowWidth(), navPos.y + 91.0f),
        ImGui::GetColorU32(p.borderSubtle));
    ImGui::EndChild();

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 1.0f));
    ImGui::BeginChild("##ExplorerTreeScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);

    const auto& rootEntries = entriesFor(browseRoot_);
    if (rootEntries.empty()) {
        ImGui::SetCursorPos(ImVec2(10.0f, 8.0f));
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("explorer.empty").c_str());
    } else if (!filterText_.empty()) {
        std::size_t rendered = 0;
        renderFilteredMatches(browseRoot_, 0, rendered);
    } else {
        renderDirectoryChildren(browseRoot_, 0);
        if (atWorkspaceRoot) {
            for (const auto& gitFile : gitService_.summary().files) {
                if (gitFile.effectiveState == core::git::GitFileState::Deleted) {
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
