#pragma once

#include "synapse/core/ax/IAgentProvider.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

namespace synapse::core::ax {

class CliBridgeAgentProvider final : public IAgentProvider {
public:
    explicit CliBridgeAgentProvider(const project::WorkspaceService& workspaceService);

    std::string name() const override;
    bool isConfigured() const override;
    AgentPromptResponse sendPrompt(const AgentPromptRequest& request) const override;

private:
    const project::WorkspaceService& workspaceService_;
};

}
