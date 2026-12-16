#include "synapse/core/ax/CliBridgeAgentProvider.hpp"

#include <array>
#include <cstdio>
#include <sstream>

#ifdef _WIN32
#include <filesystem>
#include <fstream>
#endif

namespace synapse::core::ax {

namespace {

#ifndef _WIN32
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
#endif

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

#ifdef _WIN32
    std::error_code ec;
    const auto payloadFile = std::filesystem::temp_directory_path(ec) / "synapsecode_agent_payload.json";
    {
        std::ofstream out(payloadFile, std::ios::binary | std::ios::trunc);
        out << payload.dump();
    }
    const std::string fullCommand =
        "type \"" + payloadFile.string() + "\" | " + command + " 2>&1";
    FILE* pipe = _popen(fullCommand.c_str(), "r");
#else
    const std::string fullCommand =
        "printf %s " + shellEscapeSingleQuoted(payload.dump()) + " | " + command + " 2>&1";
    FILE* pipe = popen(fullCommand.c_str(), "r");
#endif
    if (pipe == nullptr) {
        return AgentPromptResponse{false, {}, "Failed to launch external CLI agent process"};
    }

    std::ostringstream output;
    std::array<char, 512> buffer{};
    while (std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
        output << buffer.data();
    }

#ifdef _WIN32
    const int exitCode = _pclose(pipe);
    std::filesystem::remove(payloadFile, ec);
#else
    const int exitCode = pclose(pipe);
#endif
    if (exitCode != 0) {
        return AgentPromptResponse{false, output.str(), "External CLI agent exited with non-zero status"};
    }
    return AgentPromptResponse{true, output.str(), {}};
}

}
