#pragma once

#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/layout/ResponsiveLayout.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <string>

namespace synapse::ui::views {

struct TopBarState {
    bool showLeftPanel{true};
    bool showRightPanel{true};
    bool leftShowsProject{false};
    layout::CompactTab compactTab{layout::CompactTab::Editor};
    layout::Breakpoint breakpoint{layout::Breakpoint::Wide};
    std::string workspaceInput;
    std::string statusBanner;
};

class TopBarView {
public:
    TopBarView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void render(const ImVec2& size, TopBarState& state);

private:
    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
};

}
