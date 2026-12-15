#pragma once

#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/plugin/PluginApi.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace synapse::core::plugins {

struct PluginCommandInfo {
    std::string pluginId;
    std::string commandId;
    std::string fullId;
    std::string title;
    std::string description;
    std::string shortcutHint;
};

struct LoadedPluginInfo {
    std::string id;
    std::string name;
    std::string version;
    std::string description;
    std::filesystem::path libraryPath;
    std::vector<PluginCommandInfo> commands;
};

struct PluginExecutionResult {
    bool ok{false};
    std::string error;
};

class PluginManager {
public:
    PluginManager(
        const filesystem::IFileSystem& fileSystem,
        project::WorkspaceService& workspaceService,
        editor::EditorService& editorService,
        diff::AgentChangeReviewService* reviewService = nullptr,
        ax::AgentToolRegistry* toolRegistry = nullptr);
    ~PluginManager();

    PluginManager(const PluginManager&) = delete;
    PluginManager& operator=(const PluginManager&) = delete;

    std::size_t discoverAndLoad(const std::vector<std::filesystem::path>& searchDirs);
    bool loadLibrary(const std::filesystem::path& libraryPath, std::string* outError = nullptr);
    void unloadAll();

    std::vector<LoadedPluginInfo> loadedPlugins() const;
    std::vector<PluginCommandInfo> allCommands() const;

    PluginExecutionResult executeCommand(
        const std::string& pluginId,
        const std::string& commandId,
        const std::string& argsJson = "{}");
    PluginExecutionResult executeActiveFormat();

    static std::vector<std::filesystem::path> defaultSearchDirectories(const std::filesystem::path& workspaceRoot);

private:
    struct LoadedModule;

    static bool hostSetDocumentContent(void* handle, const char* path, const char* content, size_t len);
    static bool hostStageAgentReview(void* handle, const char* path, const char* content, size_t len, const char* source);
    static void hostLogMessage(void* handle, const char* message);

    const filesystem::IFileSystem& fileSystem_;
    project::WorkspaceService& workspaceService_;
    editor::EditorService& editorService_;
    diff::AgentChangeReviewService* reviewService_{nullptr};
    ax::AgentToolRegistry* toolRegistry_{nullptr};
    std::vector<std::unique_ptr<LoadedModule>> modules_;
    std::string lastLog_;
};

}
