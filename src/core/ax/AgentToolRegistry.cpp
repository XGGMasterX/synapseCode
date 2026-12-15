#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/events/Events.hpp"

#include <algorithm>

namespace synapse::core::ax {

AgentToolRegistry::AgentToolRegistry(events::IEventBus* eventBus)
    : eventBus_(eventBus) {}

void AgentToolRegistry::registerTool(std::unique_ptr<IAgentTool> tool) {
    if (!tool) {
        return;
    }
    const std::string name = tool->spec().name;
    tools_[name] = std::move(tool);
}

bool AgentToolRegistry::hasTool(const std::string& name) const {
    return tools_.contains(name);
}

std::vector<AgentToolSpec> AgentToolRegistry::listSpecs() const {
    std::vector<AgentToolSpec> specs;
    specs.reserve(tools_.size());
    for (const auto& [name, tool] : tools_) {
        specs.push_back(tool->spec());
    }
    std::sort(specs.begin(), specs.end(),
              [](const AgentToolSpec& lhs, const AgentToolSpec& rhs) {
                  return lhs.name < rhs.name;
              });
    return specs;
}

nlohmann::json AgentToolRegistry::manifest() const {
    nlohmann::json toolsJson = nlohmann::json::array();
    for (const auto& spec : listSpecs()) {
        toolsJson.push_back(spec.toJson());
    }
    return nlohmann::json{
        {"protocol", "synapse-ax/1.0"},
        {"tools", toolsJson},
    };
}

AgentResult AgentToolRegistry::execute(const std::string& toolName, const nlohmann::json& args) {
    const auto it = tools_.find(toolName);
    if (it == tools_.end()) {
        return AgentResult::failure("Unknown AX tool: " + toolName);
    }

    AgentResult result = it->second->execute(args.is_object() ? args : nlohmann::json::object());

    constexpr std::size_t kMaxHistory = 100;
    history_.push_back(AgentExecutionRecord{toolName, args, result});
    if (history_.size() > kMaxHistory) {
        history_.erase(history_.begin());
    }

    if (eventBus_ != nullptr) {
        eventBus_->publish(events::AgentToolExecutedEvent{
            toolName,
            result.ok,
            result.ok ? "ok" : result.error});
    }
    return result;
}

const std::vector<AgentExecutionRecord>& AgentToolRegistry::history() const noexcept {
    return history_;
}

void AgentToolRegistry::clearHistory() {
    history_.clear();
}

}
