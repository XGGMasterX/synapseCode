#pragma once

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

namespace synapse::core::ax {

struct AgentPromptRequest {
    std::string prompt;
    std::filesystem::path workspaceRoot;
    nlohmann::json projectContext = nlohmann::json::object();
    std::string activeFile;
};

struct AgentPromptResponse {
    bool ok{false};
    std::string output;
    std::string error;
};

class IAgentProvider {
public:
    virtual ~IAgentProvider() = default;

    virtual std::string name() const = 0;
    virtual bool isConfigured() const = 0;
    virtual AgentPromptResponse sendPrompt(const AgentPromptRequest& request) const = 0;
};

}
