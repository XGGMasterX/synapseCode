#pragma once

#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/IAgentProvider.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <string>
#include <vector>

namespace synapse::ui::views {

class AxAssistantView final : public IView {
public:
    AxAssistantView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        core::ax::AgentToolRegistry& toolRegistry,
        const core::ax::IAgentProvider& agentProvider,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void render(const ImVec2& size) override;

private:
    struct StreamEntry {
        std::string title;
        bool ok{true};
        std::string body;
    };

    void runTool(const std::string& toolName, const nlohmann::json& args);

    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    core::ax::AgentToolRegistry& toolRegistry_;
    const core::ax::IAgentProvider& agentProvider_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;

    int selectedToolIndex_{0};
    std::string argsInput_{"{}"};
    std::string promptInput_;
    std::vector<StreamEntry> stream_;
};

}
