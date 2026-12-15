#pragma once

#include "synapse/cli/CliDispatcher.hpp"
#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <string>
#include <vector>

namespace synapse::ui::views {

class BottomPanelView final : public IView {
public:
    BottomPanelView(
        core::i18n::ILocalizationService& i18n,
        cli::CliDispatcher& cliDispatcher,
        core::ax::AgentToolRegistry& toolRegistry,
        core::build::AsyncBuildService& buildService,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void focusBuildTab() noexcept;
    void render(const ImVec2& size) override;

private:
    struct ConsoleLine {
        std::string command;
        bool ok{true};
        std::string output;
    };

    static std::vector<std::string> splitArgs(const std::string& line);
    void executeCommand(const std::string& raw);

    core::i18n::ILocalizationService& i18n_;
    cli::CliDispatcher& cliDispatcher_;
    core::ax::AgentToolRegistry& toolRegistry_;
    core::build::AsyncBuildService& buildService_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;

    int activeTab_{0};
    std::string commandInput_;
    std::vector<ConsoleLine> consoleLog_;
};

}
