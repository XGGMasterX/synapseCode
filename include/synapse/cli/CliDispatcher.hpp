#pragma once

#include "synapse/core/ax/AgentToolRegistry.hpp"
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
        core::ax::AgentToolRegistry& toolRegistry);

    CliResponse dispatch(const std::vector<std::string>& args);
    int runRepl(std::istream& input, std::ostream& output);

private:
    static std::string usageText();
    static nlohmann::json parseScalarOrJson(const std::string& raw);
    static std::string formatInspectHuman(const nlohmann::json& data);
    static std::string formatTreeHuman(const nlohmann::json& node, int indent = 0);

    core::project::WorkspaceService& workspaceService_;
    core::ax::AgentToolRegistry& toolRegistry_;
};

}
