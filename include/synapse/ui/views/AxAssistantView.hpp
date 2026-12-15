#pragma once

#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/IAgentProvider.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/ipc/IIpcTransport.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <optional>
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
        const core::ipc::IIpcServer* ipcServer,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void render(const ImVec2& size) override;

private:
    struct StreamEntry {
        std::string title;
        bool ok{true};
        std::string body;
        std::optional<nlohmann::json> extractedAction;
    };

    static std::optional<nlohmann::json> extractAxAction(const std::string& text);
    void runTool(const std::string& toolName, const nlohmann::json& args);

    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    core::ax::AgentToolRegistry& toolRegistry_;
    const core::ax::IAgentProvider& agentProvider_;
    const core::ipc::IIpcServer* ipcServer_{nullptr};
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;

    bool agentMode_{false};
    int selectedToolIndex_{0};
    std::string composerInput_;
    std::vector<StreamEntry> stream_;
};

}
