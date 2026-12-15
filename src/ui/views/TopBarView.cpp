#include "synapse/ui/views/TopBarView.hpp"

#include <imgui_stdlib.h>

namespace synapse::ui::views {

TopBarView::TopBarView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      boxes_(boxes),
      theme_(theme) {}

void TopBarView::render(const ImVec2& size, TopBarState& state) {
    if (!boxes_.beginPanelBox("##TopBarBox", size, false)) {
        boxes_.endPanelBox();
        return;
    }

    const auto& p = theme_.palette();
    boxes_.badge(i18n_.translate("app.title"), p.accent);

    ImGui::SameLine();
    const auto& meta = workspace_.metadata();
    boxes_.badge(
        core::project::toString(meta.buildSystem) + " | " + core::project::toString(meta.ecosystem),
        meta.buildSystem == core::project::BuildSystem::Unknown ? p.textMuted : p.success);

    ImGui::SameLine();
    const float inputWidth = (state.breakpoint == layout::Breakpoint::Compact) ? 140.0f : 230.0f;
    ImGui::SetNextItemWidth(inputWidth);
    const std::string placeholder = i18n_.translate("topbar.workspace_path_placeholder");
    if (ImGui::InputTextWithHint(
            "##WorkspacePath",
            placeholder.c_str(),
            &state.workspaceInput,
            ImGuiInputTextFlags_EnterReturnsTrue)) {
        if (workspace_.openWorkspace(state.workspaceInput)) {
            state.statusBanner = i18n_.translate("status.workspace_ready");
        }
    }

    ImGui::SameLine();
    if (boxes_.boxButton(i18n_.translate("topbar.open_workspace") + "##OpenWs", ImVec2(0.0f, 28.0f), true)) {
        if (workspace_.openWorkspace(state.workspaceInput)) {
            state.statusBanner = i18n_.translate("status.workspace_ready");
        }
    }

    ImGui::SameLine();
    if (boxes_.boxButton(i18n_.translate("topbar.save") + "##SaveDoc", ImVec2(0.0f, 28.0f), false,
                         editor_.activeDocument() == nullptr)) {
        if (editor_.saveActive() && editor_.activeDocument() != nullptr) {
            state.statusBanner = i18n_.format(
                "status.file_saved",
                {{"file", editor_.activeDocument()->displayName()}});
        }
    }

    ImGui::SameLine();
    if (boxes_.boxButton(i18n_.translate("topbar.undo") + "##UndoDoc", ImVec2(0.0f, 28.0f), false,
                         !editor_.canUndo())) {
        editor_.undo();
    }

    ImGui::SameLine();
    if (boxes_.boxButton(i18n_.translate("topbar.redo") + "##RedoDoc", ImVec2(0.0f, 28.0f), false,
                         !editor_.canRedo())) {
        editor_.redo();
    }

    if (state.breakpoint != layout::Breakpoint::Compact) {
        ImGui::SameLine();
        if (boxes_.boxToggle(i18n_.translate("topbar.explorer") + "##ToggleLeft", state.showLeftPanel,
                             ImVec2(0.0f, 28.0f))) {
            state.showLeftPanel = !state.showLeftPanel;
        }
        ImGui::SameLine();
        if (boxes_.boxToggle(i18n_.translate("topbar.ax_panel") + "##ToggleRight", state.showRightPanel,
                             ImVec2(0.0f, 28.0f))) {
            state.showRightPanel = !state.showRightPanel;
        }
    }

    const auto locales = i18n_.availableLocales();
    if (!locales.empty()) {
        ImGui::SameLine();
        for (const auto& loc : locales) {
            const bool isActive = loc.code == i18n_.activeLocale();
            std::string upperCode = loc.code;
            for (char& ch : upperCode) {
                ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            }
            if (boxes_.boxToggle(upperCode + "##Locale_" + loc.code, isActive, ImVec2(40.0f, 28.0f))) {
                i18n_.setLocale(loc.code);
                workspace_.updateConfig("locale", loc.code);
            }
            ImGui::SameLine();
        }
        ImGui::NewLine();
    }

    if (state.breakpoint == layout::Breakpoint::Compact) {
        if (boxes_.boxToggle(i18n_.translate("topbar.explorer") + "##CTabExp",
                             state.compactTab == layout::CompactTab::Explorer, ImVec2(0.0f, 26.0f))) {
            state.compactTab = layout::CompactTab::Explorer;
        }
        ImGui::SameLine();
        if (boxes_.boxToggle(i18n_.translate("topbar.editor") + "##CTabEd",
                             state.compactTab == layout::CompactTab::Editor, ImVec2(0.0f, 26.0f))) {
            state.compactTab = layout::CompactTab::Editor;
        }
        ImGui::SameLine();
        if (boxes_.boxToggle(i18n_.translate("topbar.project") + "##CTabProj",
                             state.compactTab == layout::CompactTab::Project, ImVec2(0.0f, 26.0f))) {
            state.compactTab = layout::CompactTab::Project;
        }
        ImGui::SameLine();
        if (boxes_.boxToggle(i18n_.translate("topbar.ax_panel") + "##CTabAx",
                             state.compactTab == layout::CompactTab::Ax, ImVec2(0.0f, 26.0f))) {
            state.compactTab = layout::CompactTab::Ax;
        }
    }

    boxes_.endPanelBox();
}

}
