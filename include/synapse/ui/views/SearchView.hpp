#pragma once

#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace synapse::ui::views {

class SearchView final : public IView {
public:
    SearchView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        core::ax::AgentToolRegistry& toolRegistry,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme,
        std::function<void(std::size_t)> onMatchOpened = {});

    void render(const ImVec2& size) override;

private:
    struct SearchMatch {
        std::string file;
        std::size_t line{1};
        std::string preview;
    };

    void runSearch();

    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    core::ax::AgentToolRegistry& toolRegistry_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::function<void(std::size_t)> onMatchOpened_;

    std::string query_;
    std::string lastExecutedQuery_;
    std::vector<SearchMatch> matches_;
};

}
