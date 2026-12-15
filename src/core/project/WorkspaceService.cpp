#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/events/Events.hpp"

namespace synapse::core::project {

WorkspaceService::WorkspaceService(
    const filesystem::IFileSystem& fileSystem,
    const ProjectAnalyzerRegistry& analyzerRegistry,
    events::IEventBus* eventBus)
    : fileSystem_(fileSystem),
      analyzerRegistry_(analyzerRegistry),
      eventBus_(eventBus) {}

bool WorkspaceService::openWorkspace(const std::filesystem::path& rootPath) {
    if (!fileSystem_.isDirectory(rootPath)) {
        return false;
    }
    std::error_code ec;
    const auto canonical = std::filesystem::weakly_canonical(rootPath, ec);
    rootPath_ = ec ? rootPath : canonical;
    return refresh();
}

bool WorkspaceService::refresh() {
    if (rootPath_.empty() || !fileSystem_.isDirectory(rootPath_)) {
        return false;
    }
    metadata_ = analyzerRegistry_.analyzeWorkspace(rootPath_);
    fileTree_ = fileSystem_.listTree(rootPath_, 6);
    loadConfig();
    if (config_.activeTarget.empty() && !metadata_.targets.empty()) {
        config_.activeTarget = metadata_.targets.front().name;
    }
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::WorkspaceLoadedEvent{rootPath_, metadata_.projectName});
    }
    return true;
}

const std::filesystem::path& WorkspaceService::rootPath() const noexcept {
    return rootPath_;
}

const ProjectMetadata& WorkspaceService::metadata() const noexcept {
    return metadata_;
}

const filesystem::FileEntry& WorkspaceService::fileTree() const noexcept {
    return fileTree_;
}

const WorkspaceConfig& WorkspaceService::config() const noexcept {
    return config_;
}

std::filesystem::path WorkspaceService::configFilePath() const {
    return rootPath_ / ".synapsecode" / "workspace.json";
}

void WorkspaceService::loadConfig() {
    config_ = WorkspaceConfig{};
    const auto raw = fileSystem_.readText(configFilePath());
    if (!raw.has_value()) {
        return;
    }
    try {
        config_ = WorkspaceConfig::fromJson(nlohmann::json::parse(*raw));
    } catch (const nlohmann::json::exception&) {
    }
}

bool WorkspaceService::updateConfig(const std::string& key, const nlohmann::json& value) {
    if (!config_.setValue(key, value)) {
        return false;
    }
    if (!rootPath_.empty()) {
        saveConfig();
    }
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::ConfigUpdatedEvent{key, value.dump()});
    }
    return true;
}

bool WorkspaceService::saveConfig() {
    if (rootPath_.empty()) {
        return false;
    }
    return fileSystem_.writeText(configFilePath(), config_.toJson().dump(2) + "\n");
}

}
