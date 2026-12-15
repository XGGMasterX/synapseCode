#pragma once

#include "synapse/core/build/IBuildRunner.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"

namespace synapse::core::build {

class CMakeBuildRunner final : public IBuildRunner {
public:
    explicit CMakeBuildRunner(const filesystem::IFileSystem& fileSystem);

    bool supports(project::BuildSystem buildSystem) const override;
    CommandPlan plan(
        BuildAction action,
        const std::filesystem::path& workspaceRoot,
        const project::ProjectMetadata& metadata,
        const project::WorkspaceConfig& config,
        const ToolchainInfo& toolchain) const override;

private:
    const filesystem::IFileSystem& fileSystem_;
};

class GradleBuildRunner final : public IBuildRunner {
public:
    explicit GradleBuildRunner(const filesystem::IFileSystem& fileSystem);

    bool supports(project::BuildSystem buildSystem) const override;
    CommandPlan plan(
        BuildAction action,
        const std::filesystem::path& workspaceRoot,
        const project::ProjectMetadata& metadata,
        const project::WorkspaceConfig& config,
        const ToolchainInfo& toolchain) const override;

private:
    const filesystem::IFileSystem& fileSystem_;
};

}
