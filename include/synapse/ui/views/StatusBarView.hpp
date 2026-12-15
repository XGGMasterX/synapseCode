#pragma once

#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/git/IGitService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/layout/ResponsiveLayout.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <string>

namespace synapse::ui::views {

class StatusBarView {
public:
    StatusBarView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        const core::git::IGitService& gitService,
        const core::diff::AgentChangeReviewService& reviewService,
        const core::build::AsyncBuildService& buildService,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void render(
        const ImVec2& size,
        layout::Breakpoint breakpoint,
        core::editor::CursorPosition cursor,
        const std::string& banner);

private:
    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    const core::git::IGitService& gitService_;
    const core::diff::AgentChangeReviewService& reviewService_;
    const core::build::AsyncBuildService& buildService_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
};

}
