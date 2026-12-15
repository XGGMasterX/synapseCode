#pragma once

#include "synapse/core/events/IEventBus.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceConfig.hpp"

#include <filesystem>
#include <vector>

namespace synapse::core::project {

class WorkspaceService {
public:
    WorkspaceService(
        const filesystem::IFileSystem& fileSystem,
        const ProjectAnalyzerRegistry& analyzerRegistry,
        events::IEventBus* eventBus = nullptr);

    bool openWorkspace(
        const std::filesystem::path& rootPath,
        const std::filesystem::path& explicitProjectRoot = {});
    bool setProjectRoot(const std::filesystem::path& projectRoot);
    bool refresh();

    const std::filesystem::path& rootPath() const noexcept;
    const std::filesystem::path& projectRoot() const noexcept;
    const std::vector<std::filesystem::path>& discoveredProjectRoots() const noexcept;
    const ProjectMetadata& metadata() const noexcept;
    const filesystem::FileEntry& fileTree() const noexcept;
    const WorkspaceConfig& config() const noexcept;

    bool updateConfig(const std::string& key, const nlohmann::json& value);
    bool saveConfig();

    std::filesystem::path configFilePath() const;

private:
    void loadConfig();
    void discoverNestedProjectRoots();
    std::filesystem::path resolveConfiguredProjectRoot() const;
    bool hasBuildMarker(const std::filesystem::path& dir) const;

    const filesystem::IFileSystem& fileSystem_;
    const ProjectAnalyzerRegistry& analyzerRegistry_;
    events::IEventBus* eventBus_{nullptr};
    std::filesystem::path rootPath_;
    std::filesystem::path projectRoot_;
    std::vector<std::filesystem::path> discoveredProjectRoots_;
    ProjectMetadata metadata_;
    filesystem::FileEntry fileTree_;
    WorkspaceConfig config_;
};

}
