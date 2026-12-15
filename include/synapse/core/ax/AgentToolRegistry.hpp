#pragma once

#include "synapse/core/ax/IAgentTool.hpp"
#include "synapse/core/events/IEventBus.hpp"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace synapse::core::ax {

struct AgentExecutionRecord {
    std::string toolName;
    nlohmann::json arguments;
    AgentResult result;
};

class AgentToolRegistry {
public:
    explicit AgentToolRegistry(events::IEventBus* eventBus = nullptr);

    void registerTool(std::unique_ptr<IAgentTool> tool);
    bool hasTool(const std::string& name) const;
    std::vector<AgentToolSpec> listSpecs() const;
    nlohmann::json manifest() const;

    AgentResult execute(const std::string& toolName, const nlohmann::json& args);
    const std::vector<AgentExecutionRecord>& history() const noexcept;
    void clearHistory();

private:
    events::IEventBus* eventBus_{nullptr};
    std::unordered_map<std::string, std::unique_ptr<IAgentTool>> tools_;
    std::vector<AgentExecutionRecord> history_;
};

}
