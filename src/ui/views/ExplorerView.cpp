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
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    std::function<void()> onFileOpened)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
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

void ExplorerView::renderEntry(const core::filesystem::FileEntry& entry, int depth) {
    if (!matchesFilter(entry)) {
        return;
    }

    const std::string key = entry.path.generic_string();
    if (entry.isDirectory) {
        const bool expanded = !filterText_.empty() || expandedDirs_.contains(key);
        if (boxes_.boxTreeRow("##dir_" + key, depth, entry.name, "", true, expanded, false)) {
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
    } else {
        const auto* active = editor_.activeDocument();
        const bool selected = active != nullptr && active->path() == entry.path;
        const std::string lang = core::editor::Document::detectLanguageId(entry.path);
        if (boxes_.boxTreeRow("##file_" + key, depth, entry.name, lang, false, false, selected)) {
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

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 1.0f));
    ImGui::BeginChild("##ExplorerTreeScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    const auto& tree = workspace_.fileTree();
    if (tree.children.empty()) {
        ImGui::SetCursorPos(ImVec2(10.0f, 8.0f));
        ImGui::TextColored(theme_.palette().textMuted, "%s", i18n_.translate("explorer.empty").c_str());
    } else {
        for (const auto& child : tree.children) {
            renderEntry(child, 0);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    boxes_.endBox();
}

}
