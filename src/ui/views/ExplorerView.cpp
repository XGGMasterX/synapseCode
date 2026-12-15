#include "synapse/ui/views/ExplorerView.hpp"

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

void ExplorerView::renderEntry(
    const core::filesystem::FileEntry& entry,
    int depth,
    std::size_t& fileCounter) {
    if (!matchesFilter(entry)) {
        return;
    }

    const float indentPx = static_cast<float>(depth) * 12.0f;
    if (indentPx > 0.0f) {
        ImGui::Indent(indentPx);
    }

    const std::string key = entry.path.generic_string();
    if (entry.isDirectory) {
        const bool expanded = !filterText_.empty() || expandedDirs_.contains(key);
        const std::string prefix = expanded ? "[-] " : "[+] ";
        if (boxes_.boxTile("##dir_" + key, prefix + entry.name, "", expanded, 28.0f)) {
            if (expandedDirs_.contains(key)) {
                expandedDirs_.erase(key);
            } else {
                expandedDirs_.insert(key);
            }
        }
        if (expanded) {
            for (const auto& child : entry.children) {
                renderEntry(child, depth + 1, fileCounter);
            }
        }
    } else {
        ++fileCounter;
        const auto* active = editor_.activeDocument();
        const bool selected = active != nullptr && active->path() == entry.path;
        if (boxes_.boxTile("##file_" + key, entry.name, "", selected, 28.0f)) {
            if (editor_.openFile(entry.path) && onFileOpened_) {
                onFileOpened_();
            }
        }
    }

    if (indentPx > 0.0f) {
        ImGui::Unindent(indentPx);
    }
}

void ExplorerView::render(const ImVec2& size) {
    if (!boxes_.beginPanelBox("##ExplorerPanel", size, true)) {
        boxes_.endPanelBox();
        return;
    }

    const auto& tree = workspace_.fileTree();
    boxes_.sectionHeader(i18n_.translate("explorer.title"), workspace_.metadata().projectName);

    ImGui::SetNextItemWidth(-1.0f);
    const std::string hint = i18n_.translate("explorer.filter_placeholder");
    ImGui::InputTextWithHint("##FileFilter", hint.c_str(), &filterText_);
    ImGui::Spacing();

    if (tree.children.empty()) {
        ImGui::TextColored(theme_.palette().textMuted, "%s", i18n_.translate("explorer.empty").c_str());
    } else {
        std::size_t fileCount = 0;
        for (const auto& child : tree.children) {
            renderEntry(child, 0, fileCount);
        }
    }

    boxes_.endPanelBox();
}

}
