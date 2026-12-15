#include "synapse/core/ax/CliBridgeAgentProvider.hpp"

#include <array>
#include <cstdio>
#include <sstream>

namespace synapse::core::ax {

namespace {

std::string shellEscapeSingleQuoted(const std::string& input) {
    std::string escaped = "'";
    for (char c : input) {
        if (c == '\'') {
            escaped += "'\\''";
        } else {
            escaped.push_back(c);
        }
    }
    escaped.push_back('\'');
    return escaped;
}

}

CliBridgeAgentProvider::CliBridgeAgentProvider(const project::WorkspaceService& workspaceService)
    : workspaceService_(workspaceService) {}

std::string CliBridgeAgentProvider::name() const {
    return "CliBridgeAgentProvider";
}

bool CliBridgeAgentProvider::isConfigured() const {
    return !workspaceService_.config().agentCliCommand.empty();
}

AgentPromptResponse CliBridgeAgentProvider::sendPrompt(const AgentPromptRequest& request) const {
    const std::string command = workspaceService_.config().agentCliCommand;
    if (command.empty()) {
        return AgentPromptResponse{
            false,
            {},
            "No external agent CLI configured. Set 'agentCliCommand' in Project Configuration or via 'project.config.set'."};
    }

    const nlohmann::json payload{
        {"prompt", request.prompt},
        {"workspaceRoot", request.workspaceRoot.generic_string()},
        {"activeFile", request.activeFile},
        {"project", request.projectContext},
    };

    const std::string fullCommand =
        "printf %s " + shellEscapeSingleQuoted(payload.dump()) + " | " + command + " 2>&1";

    FILE* pipe = popen(fullCommand.c_str(), "r");
    if (pipe == nullptr) {
        return AgentPromptResponse{false, {}, "Failed to launch external CLI agent process"};
    }

    std::ostringstream output;
    std::array<char, 512> buffer{};
    while (std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
        output << buffer.data();
    }

    const int exitCode = pclose(pipe);
    if (exitCode != 0) {
        return AgentPromptResponse{false, output.str(), "External CLI agent exited with non-zero status"};
    }
    return AgentPromptResponse{true, output.str(), {}};
}

}
