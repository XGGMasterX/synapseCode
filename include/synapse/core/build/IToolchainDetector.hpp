#pragma once

#include "synapse/core/build/ToolchainInfo.hpp"
#include "synapse/core/project/ProjectMetadata.hpp"
#include "synapse/core/project/WorkspaceConfig.hpp"

#include <filesystem>

namespace synapse::core::build {

class IToolchainDetector {
public:
    virtual ~IToolchainDetector() = default;

    virtual bool supports(const project::ProjectMetadata& metadata) const = 0;
    virtual ToolchainInfo detect(
        const std::filesystem::path& workspaceRoot,
        const project::ProjectMetadata& metadata,
        const project::WorkspaceConfig& config) const = 0;
};

}
