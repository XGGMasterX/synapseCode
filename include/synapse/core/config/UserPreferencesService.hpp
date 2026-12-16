#pragma once

#include "synapse/core/filesystem/IFileSystem.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace synapse::core::config {

struct RecentProjectEntry {
    std::string path;
    std::string projectRoot;
    std::string name;
    std::string ecosystem;
    std::int64_t lastOpenedEpoch{0};
};

struct UserPreferences {
    std::string lastWorkspace;
    std::string lastProjectRoot;
    bool reopenLastProject{true};
    std::string locale{"en"};
    std::string theme{"carbon-dark"};
    int defaultTabSize{4};
    int defaultParallelJobs{4};
    std::string defaultAgentCliCommand;
    std::vector<RecentProjectEntry> recentProjects;
};

class UserPreferencesService {
public:
    UserPreferencesService(
        const filesystem::IFileSystem& fileSystem,
        std::filesystem::path configFilePath = {});

    bool load();
    bool save() const;

    const UserPreferences& preferences() const noexcept;
    const std::filesystem::path& configFilePath() const noexcept;

    void setReopenLastProject(bool reopen);
    void setLocale(const std::string& locale);
    void setTheme(const std::string& theme);
    void setDefaultTabSize(int tabSize);
    void setDefaultParallelJobs(int jobs);
    void setDefaultAgentCliCommand(const std::string& command);

    void recordProjectOpened(
        const std::filesystem::path& workspacePath,
        const std::string& projectRoot,
        const std::string& projectName,
        const std::string& ecosystem);
    void removeRecentProject(const std::string& workspacePath);

    static std::filesystem::path defaultPreferencesPath();

private:
    static std::string normalizePathKey(const std::filesystem::path& path);

    const filesystem::IFileSystem& fileSystem_;
    std::filesystem::path configFilePath_;
    UserPreferences prefs_;
};

}
