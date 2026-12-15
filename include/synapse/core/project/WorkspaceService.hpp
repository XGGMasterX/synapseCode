#pragma once

#include "synapse/core/events/IEventBus.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceConfig.hpp"

#include <filesystem>

namespace synapse::core::project {

class WorkspaceService {
public:
    WorkspaceService(
        const filesystem::IFileSystem& fileSystem,
        const ProjectAnalyzerRegistry& analyzerRegistry,
        events::IEventBus* eventBus = nullptr);

    bool openWorkspace(const std::filesystem::path& rootPath);
    bool refresh();

    const std::filesystem::path& rootPath() const noexcept;
    const ProjectMetadata& metadata() const noexcept;
    const filesystem::FileEntry& fileTree() const noexcept;
    const WorkspaceConfig& config() const noexcept;

    bool updateConfig(const std::string& key, const nlohmann::json& value);
    bool saveConfig();

    std::filesystem::path configFilePath() const;

private:
    void loadConfig();

    const filesystem::IFileSystem& fileSystem_;
    const ProjectAnalyzerRegistry& analyzerRegistry_;
    events::IEventBus* eventBus_{nullptr};
    std::filesystem::path rootPath_;
    ProjectMetadata metadata_;
    filesystem::FileEntry fileTree_;
    WorkspaceConfig config_;
};

}
