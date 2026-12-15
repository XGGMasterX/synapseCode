#pragma once

#include "synapse/core/build/IToolchainDetector.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"

#include <memory>
#include <vector>

namespace synapse::core::build {

class CMakeToolchainDetector final : public IToolchainDetector {
public:
    explicit CMakeToolchainDetector(const filesystem::IFileSystem& fileSystem);

    bool supports(const project::ProjectMetadata& metadata) const override;
    ToolchainInfo detect(
        const std::filesystem::path& workspaceRoot,
        const project::ProjectMetadata& metadata,
        const project::WorkspaceConfig& config) const override;

    static void parseCMakeCache(const std::string& cacheText, ToolchainInfo& info);
    static void parsePresetsToolchain(
        const std::string& presetsJson,
        const std::string& requestedPreset,
        ToolchainInfo& info);

private:
    const filesystem::IFileSystem& fileSystem_;
};

class GradleToolchainDetector final : public IToolchainDetector {
public:
    explicit GradleToolchainDetector(const filesystem::IFileSystem& fileSystem);

    bool supports(const project::ProjectMetadata& metadata) const override;
    ToolchainInfo detect(
        const std::filesystem::path& workspaceRoot,
        const project::ProjectMetadata& metadata,
        const project::WorkspaceConfig& config) const override;

private:
    const filesystem::IFileSystem& fileSystem_;
};

class ToolchainDetectorRegistry {
public:
    void registerDetector(std::unique_ptr<IToolchainDetector> detector);
    ToolchainInfo detect(
        const std::filesystem::path& workspaceRoot,
        const project::ProjectMetadata& metadata,
        const project::WorkspaceConfig& config) const;

private:
    std::vector<std::unique_ptr<IToolchainDetector>> detectors_;
};

}
