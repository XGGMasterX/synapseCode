#pragma once

#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/plugins/PluginManager.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/layout/ResponsiveLayout.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"
#include "synapse/ui/widgets/FolderPickerModal.hpp"

#include <functional>
#include <string>

namespace synapse::ui::views {

enum class SidebarSection {
    Explorer,
    Search,
    SourceControl,
    Project
};

struct WorkbenchState {
    bool showLeftSidebar{true};
    bool showRightSidebar{false};
    bool showBottomPanel{false};
    bool showMinimap{true};
    bool showThemeSettings{false};
    bool showMainMenu{false};
    bool reopenWorkspaceModal{false};
    SidebarSection leftSection{SidebarSection::Explorer};
    layout::CompactTab compactTab{layout::CompactTab::Editor};
    layout::Breakpoint breakpoint{layout::Breakpoint::Wide};
    std::string workspaceInput;
    std::string projectRootInput;
    std::string statusBanner;
    float leftSidebarWidth{250.0f};
    float rightSidebarWidth{330.0f};
    float bottomPanelHeight{190.0f};
};

class TopBarView {
public:
    TopBarView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        core::build::AsyncBuildService& buildService,
        core::plugins::PluginManager* pluginManager,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme,
        std::function<void(core::build::BuildAction)> onBuildRequested = {},
        widgets::FolderPickerRequestFn onBrowseFolder = {});

    void render(const ImVec2& size, WorkbenchState& state);

private:
    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    core::build::AsyncBuildService& buildService_;
    core::plugins::PluginManager* pluginManager_{nullptr};
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::function<void(core::build::BuildAction)> onBuildRequested_;
    widgets::FolderPickerRequestFn onBrowseFolder_;
    bool openWorkspacePopupRequested_{false};
};

}
