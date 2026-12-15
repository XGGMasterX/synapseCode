#pragma once

#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ipc/IIpcTransport.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace synapse::cli {

struct CliResponse {
    int exitCode{0};
    std::string output;
    std::string error;
};

class CliDispatcher {
public:
    CliDispatcher(
        core::project::WorkspaceService& workspaceService,
        core::ax::AgentToolRegistry& toolRegistry,
        const core::ipc::IIpcClient* ipcClient = nullptr);

    CliResponse dispatch(const std::vector<std::string>& args);
    int runRepl(std::istream& input, std::ostream& output, bool offline = false);

private:
    core::ax::AgentResult executeTool(
        const std::string& toolName,
        const nlohmann::json& args,
        const std::filesystem::path& workspaceRoot,
        bool offline);

    static std::string usageText();
    static nlohmann::json parseScalarOrJson(const std::string& raw);
    static std::string formatInspectHuman(const nlohmann::json& data);
    static std::string formatTreeHuman(const nlohmann::json& node, int indent = 0);

    core::project::WorkspaceService& workspaceService_;
    core::ax::AgentToolRegistry& toolRegistry_;
    const core::ipc::IIpcClient* ipcClient_{nullptr};
};

}
