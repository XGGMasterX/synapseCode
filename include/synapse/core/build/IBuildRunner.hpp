#pragma once

#include "synapse/core/build/ToolchainInfo.hpp"
#include "synapse/core/project/ProjectMetadata.hpp"
#include "synapse/core/project/WorkspaceConfig.hpp"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace synapse::core::build {

enum class BuildAction {
    Configure,
    Build,
    Run,
    Test
};

struct CommandPlan {
    bool valid{false};
    std::vector<std::string> args;
    std::filesystem::path workingDir;
    std::unordered_map<std::string, std::string> envOverrides;
    std::string displayCommand;
    std::string error;
};

std::string toString(BuildAction action);

class IBuildRunner {
public:
    virtual ~IBuildRunner() = default;

    virtual bool supports(project::BuildSystem buildSystem) const = 0;
    virtual CommandPlan plan(
        BuildAction action,
        const std::filesystem::path& workspaceRoot,
        const project::ProjectMetadata& metadata,
        const project::WorkspaceConfig& config,
        const ToolchainInfo& toolchain) const = 0;
};

}
