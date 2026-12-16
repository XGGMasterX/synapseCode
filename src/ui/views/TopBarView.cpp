#include "synapse/ui/views/TopBarView.hpp"

#include <algorithm>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

TopBarView::TopBarView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    core::build::AsyncBuildService& buildService,
    core::plugins::PluginManager* pluginManager,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    std::function<void(core::build::BuildAction)> onBuildRequested,
    widgets::FolderPickerRequestFn onBrowseFolder)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      buildService_(buildService),
      pluginManager_(pluginManager),
      boxes_(boxes),
      theme_(theme),
      onBuildRequested_(std::move(onBuildRequested)),
      onBrowseFolder_(std::move(onBrowseFolder)) {}

void TopBarView::render(const ImVec2& size, WorkbenchState& state) {
    if (!boxes_.beginBox("##TopBarBox", size, false, ImVec2(8.0f, 5.0f))) {
        boxes_.endBox();
        return;
    }

    const auto& p = theme_.palette();
    const float barWidth = ImGui::GetContentRegionAvail().x;

    if (boxes_.boxMenuButton(i18n_.translate("main_menu.button"), state.showMainMenu)) {
        state.showMainMenu = !state.showMainMenu;
    }

    ImGui::SameLine(0.0f, 4.0f);
    if (boxes_.boxMenuButton(i18n_.translate("menu.file"))) {
        ImGui::OpenPopup("##FileMenuPopup");
    }
    if (ImGui::BeginPopup("##FileMenuPopup")) {
        if (ImGui::MenuItem(i18n_.translate("menu.main_menu").c_str(), nullptr, state.showMainMenu)) {
            state.showMainMenu = !state.showMainMenu;
        }
        if (ImGui::MenuItem(i18n_.translate("menu.open_workspace").c_str())) {
            openWorkspacePopupRequested_ = true;
        }
        if (ImGui::MenuItem(
                i18n_.translate("menu.save").c_str(),
                "Ctrl+S",
                false,
                editor_.activeDocument() != nullptr)) {
            if (editor_.saveActive() && editor_.activeDocument() != nullptr) {
                state.statusBanner = i18n_.format(
                    "status.file_saved",
                    {{"file", editor_.activeDocument()->displayName()}});
            }
        }
        if (ImGui::MenuItem(i18n_.translate("menu.reload").c_str())) {
            workspace_.refresh();
            state.statusBanner = i18n_.translate("status.workspace_ready");
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine(0.0f, 2.0f);
    if (boxes_.boxMenuButton(i18n_.translate("menu.edit"))) {
        ImGui::OpenPopup("##EditMenuPopup");
    }
    if (ImGui::BeginPopup("##EditMenuPopup")) {
        if (ImGui::MenuItem(i18n_.translate("menu.undo").c_str(), "Ctrl+Z", false, editor_.canUndo())) {
            editor_.undo();
        }
        if (ImGui::MenuItem(i18n_.translate("menu.redo").c_str(), "Ctrl+Y", false, editor_.canRedo())) {
            editor_.redo();
        }
        if (pluginManager_ != nullptr) {
            ImGui::Separator();
            if (ImGui::BeginMenu(i18n_.translate("plugins.menu").c_str())) {
                const auto commands = pluginManager_->allCommands();
                if (commands.empty()) {
                    ImGui::MenuItem(i18n_.translate("plugins.none").c_str(), nullptr, false, false);
                } else {
                    for (const auto& cmd : commands) {
                        const char* shortcut = cmd.shortcutHint.empty() ? nullptr : cmd.shortcutHint.c_str();
                        if (ImGui::MenuItem(cmd.title.c_str(), shortcut, false, editor_.activeDocument() != nullptr)) {
                            const auto res = pluginManager_->executeCommand(cmd.pluginId, cmd.commandId);
                            state.statusBanner = res.ok ? cmd.title : res.error;
                        }
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem(i18n_.translate("plugins.reload").c_str())) {
                    pluginManager_->unloadAll();
                    const auto loaded = pluginManager_->discoverAndLoad(
                        core::plugins::PluginManager::defaultSearchDirectories(workspace_.rootPath()));
                    state.statusBanner = i18n_.format("plugins.loaded_count", {{"count", std::to_string(loaded)}});
                }
                ImGui::EndMenu();
            }
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine(0.0f, 2.0f);
    if (boxes_.boxMenuButton(i18n_.translate("menu.build"))) {
        ImGui::OpenPopup("##BuildMenuPopup");
    }
    if (ImGui::BeginPopup("##BuildMenuPopup")) {
        const bool isRunning = buildService_.status().running;
        if (ImGui::MenuItem(i18n_.translate("build.configure").c_str(), nullptr, false, !isRunning)) {
            if (onBuildRequested_) {
                onBuildRequested_(core::build::BuildAction::Configure);
            }
        }
        if (ImGui::MenuItem(i18n_.translate("build.build").c_str(), "F7", false, !isRunning)) {
            if (onBuildRequested_) {
                onBuildRequested_(core::build::BuildAction::Build);
            }
        }
        if (ImGui::MenuItem(i18n_.translate("build.run").c_str(), "F5", false, !isRunning)) {
            if (onBuildRequested_) {
                onBuildRequested_(core::build::BuildAction::Run);
            }
        }
        if (ImGui::MenuItem(i18n_.translate("build.test").c_str(), nullptr, false, !isRunning)) {
            if (onBuildRequested_) {
                onBuildRequested_(core::build::BuildAction::Test);
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem(i18n_.translate("build.stop").c_str(), "Shift+F5", false, isRunning)) {
            buildService_.stop();
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine(0.0f, 2.0f);
    if (boxes_.boxMenuButton(i18n_.translate("menu.view"))) {
        ImGui::OpenPopup("##ViewMenuPopup");
    }
    if (ImGui::BeginPopup("##ViewMenuPopup")) {
        if (ImGui::MenuItem(i18n_.translate("menu.toggle_sidebar").c_str(), nullptr, state.showLeftSidebar)) {
            state.showLeftSidebar = !state.showLeftSidebar;
        }
        if (ImGui::MenuItem(i18n_.translate("menu.toggle_bottom").c_str(), nullptr, state.showBottomPanel)) {
            state.showBottomPanel = !state.showBottomPanel;
        }
        if (ImGui::MenuItem(i18n_.translate("menu.toggle_ax").c_str(), nullptr, state.showRightSidebar)) {
            state.showRightSidebar = !state.showRightSidebar;
        }
        if (ImGui::MenuItem(i18n_.translate("menu.toggle_minimap").c_str(), nullptr, state.showMinimap)) {
            state.showMinimap = !state.showMinimap;
        }
        ImGui::Separator();
        if (ImGui::MenuItem(i18n_.translate("theme.menu_item").c_str(), nullptr, state.showThemeSettings)) {
            state.showThemeSettings = !state.showThemeSettings;
        }
        ImGui::EndPopup();
    }

    const std::string wsLabel = workspace_.metadata().projectName.empty()
                                    ? i18n_.translate("app.title")
                                    : workspace_.metadata().projectName;
    const float centerBoxW = std::clamp(barWidth * 0.30f, 140.0f, 320.0f);
    const float centerX = (barWidth - centerBoxW) * 0.5f;
    if (centerX > ImGui::GetCursorPosX() + 12.0f) {
        ImGui::SameLine();
        ImGui::SetCursorPosX(centerX);
        if (boxes_.boxButton(wsLabel + "##WorkspaceSwitcher", ImVec2(centerBoxW, 22.0f), false)) {
            openWorkspacePopupRequested_ = true;
        }
    }

    if (openWorkspacePopupRequested_) {
        state.workspaceInput = workspace_.rootPath().generic_string();
        state.projectRootInput = workspace_.config().projectRoot == "auto"
                                     ? ""
                                     : workspace_.config().projectRoot;
        ImGui::OpenPopup("##OpenWorkspaceModal");
        openWorkspacePopupRequested_ = false;
    } else if (state.reopenWorkspaceModal) {
        ImGui::OpenPopup("##OpenWorkspaceModal");
        state.reopenWorkspaceModal = false;
    }

    if (ImGui::BeginPopup("##OpenWorkspaceModal")) {
        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("topbar.workspace_root_label").c_str());
        ImGui::SetNextItemWidth(330.0f);
        const std::string wsHint = i18n_.translate("topbar.workspace_path_placeholder");
        bool submit = ImGui::InputTextWithHint(
            "##ModalWsPath",
            wsHint.c_str(),
            &state.workspaceInput,
            ImGuiInputTextFlags_EnterReturnsTrue);
        if (onBrowseFolder_) {
            ImGui::SameLine(0.0f, 6.0f);
            if (boxes_.boxButton(i18n_.translate("picker.browse") + "##ModalBrowseWs", ImVec2(88.0f, 22.0f))) {
                const std::filesystem::path start = state.workspaceInput;
                ImGui::CloseCurrentPopup();
                onBrowseFolder_(
                    start,
                    i18n_.translate("topbar.workspace_root_label"),
                    [&state](const std::filesystem::path& picked) {
                        state.workspaceInput = picked.generic_string();
                        state.reopenWorkspaceModal = true;
                    });
            }
        }

        ImGui::Spacing();
        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("topbar.config_root_label").c_str());
        ImGui::SetNextItemWidth(330.0f);
        const std::string cfgHint = i18n_.translate("topbar.config_root_placeholder");
        if (ImGui::InputTextWithHint(
                "##ModalCfgPath",
                cfgHint.c_str(),
                &state.projectRootInput,
                ImGuiInputTextFlags_EnterReturnsTrue)) {
            submit = true;
        }
        if (onBrowseFolder_) {
            ImGui::SameLine(0.0f, 6.0f);
            if (boxes_.boxButton(i18n_.translate("picker.browse") + "##ModalBrowseCfg", ImVec2(88.0f, 22.0f))) {
                std::filesystem::path start = state.workspaceInput;
                if (!state.projectRootInput.empty()) {
                    const std::filesystem::path cfgP(state.projectRootInput);
                    start = cfgP.is_absolute() ? cfgP : (std::filesystem::path(state.workspaceInput) / cfgP);
                }
                ImGui::CloseCurrentPopup();
                onBrowseFolder_(
                    start,
                    i18n_.translate("topbar.config_root_label"),
                    [&state](const std::filesystem::path& picked) {
                        std::error_code ec;
                        const auto rel = std::filesystem::relative(picked, state.workspaceInput, ec);
                        if (!ec && !rel.empty() && rel.generic_string().rfind("..", 0) != 0) {
                            state.projectRootInput = rel.generic_string();
                        } else {
                            state.projectRootInput = picked.generic_string();
                        }
                        state.reopenWorkspaceModal = true;
                    });
            }
        }

        ImGui::Spacing();
        if (boxes_.boxButton(i18n_.translate("topbar.open_workspace") + "##ModalOpenBtn", ImVec2(-1.0f, 24.0f), true)) {
            submit = true;
        }
        if (submit && !state.workspaceInput.empty()) {
            if (workspace_.openWorkspace(state.workspaceInput, state.projectRootInput)) {
                state.statusBanner = i18n_.translate("status.workspace_ready");
                state.showMainMenu = false;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }

    const float rightControlsW = 3.0f * 24.0f + 2.0f * 4.0f;
    const float rightStartX = std::max(ImGui::GetCursorPosX() + 8.0f, barWidth - rightControlsW + 8.0f);
    ImGui::SameLine();
    ImGui::SetCursorPosX(rightStartX);

    if (boxes_.boxPaneToggle(
            "##PaneLeft",
            widgets::PaneIcon::LeftSidebar,
            i18n_.translate("menu.toggle_sidebar"),
            state.showLeftSidebar)) {
        state.showLeftSidebar = !state.showLeftSidebar;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (boxes_.boxPaneToggle(
            "##PaneBottom",
            widgets::PaneIcon::BottomPanel,
            i18n_.translate("menu.toggle_bottom"),
            state.showBottomPanel)) {
        state.showBottomPanel = !state.showBottomPanel;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (boxes_.boxPaneToggle(
            "##PaneRight",
            widgets::PaneIcon::RightSidebar,
            i18n_.translate("menu.toggle_ax"),
            state.showRightSidebar)) {
        state.showRightSidebar = !state.showRightSidebar;
    }

    boxes_.endBox();
}

}
