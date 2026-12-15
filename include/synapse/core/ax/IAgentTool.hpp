#pragma once

#include <nlohmann/json.hpp>
#include <string>

namespace synapse::core::ax {

struct AgentToolSpec {
    std::string name;
    std::string category;
    std::string description;
    nlohmann::json parametersSchema = nlohmann::json::object();

    nlohmann::json toJson() const {
        return nlohmann::json{
            {"name", name},
            {"category", category},
            {"description", description},
            {"parameters", parametersSchema},
        };
    }
};

struct AgentResult {
    bool ok{false};
    nlohmann::json data = nlohmann::json::object();
    std::string error;

    static AgentResult success(nlohmann::json payload = nlohmann::json::object()) {
        return AgentResult{true, std::move(payload), {}};
    }

    static AgentResult failure(std::string message) {
        return AgentResult{false, nlohmann::json::object(), std::move(message)};
    }

    nlohmann::json toJson() const {
        nlohmann::json out{
            {"ok", ok},
            {"data", data},
        };
        if (!error.empty()) {
            out["error"] = error;
        }
        return out;
    }
};

class IAgentTool {
public:
    virtual ~IAgentTool() = default;

    virtual AgentToolSpec spec() const = 0;
    virtual AgentResult execute(const nlohmann::json& args) = 0;
};

}
