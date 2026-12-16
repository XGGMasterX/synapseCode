#include "synapse/core/config/UserPreferencesService.hpp"
#include "synapse/core/platform/PlatformUtils.hpp"

#include <algorithm>
#include <chrono>
#include <nlohmann/json.hpp>

namespace synapse::core::config {

namespace {

constexpr std::size_t kMaxRecentProjects = 16;

std::int64_t currentEpochSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

}

std::filesystem::path UserPreferencesService::defaultPreferencesPath() {
    return platform::userConfigDirectory() / "preferences.json";
}

std::string UserPreferencesService::normalizePathKey(const std::filesystem::path& path) {
    if (path.empty()) {
        return {};
    }
    std::error_code ec;
    const auto canon = std::filesystem::weakly_canonical(path, ec);
    return (ec ? path : canon).generic_string();
}

UserPreferencesService::UserPreferencesService(
    const filesystem::IFileSystem& fileSystem,
    std::filesystem::path configFilePath)
    : fileSystem_(fileSystem),
      configFilePath_(configFilePath.empty() ? defaultPreferencesPath() : std::move(configFilePath)) {}

bool UserPreferencesService::load() {
    const auto raw = fileSystem_.readText(configFilePath_);
    if (!raw.has_value()) {
        return false;
    }
    try {
        const auto parsed = nlohmann::json::parse(*raw);
        if (!parsed.is_object()) {
            return false;
        }
        prefs_.lastWorkspace = parsed.value("lastWorkspace", prefs_.lastWorkspace);
        prefs_.lastProjectRoot = parsed.value("lastProjectRoot", prefs_.lastProjectRoot);
        prefs_.reopenLastProject = parsed.value("reopenLastProject", prefs_.reopenLastProject);
        prefs_.locale = parsed.value("locale", prefs_.locale);
        prefs_.theme = parsed.value("theme", prefs_.theme);
        prefs_.defaultTabSize = std::clamp(parsed.value("defaultTabSize", prefs_.defaultTabSize), 2, 8);
        prefs_.defaultParallelJobs = std::clamp(parsed.value("defaultParallelJobs", prefs_.defaultParallelJobs), 1, 32);
        prefs_.defaultAgentCliCommand = parsed.value("defaultAgentCliCommand", prefs_.defaultAgentCliCommand);

        prefs_.recentProjects.clear();
        if (parsed.contains("recentProjects") && parsed["recentProjects"].is_array()) {
            for (const auto& item : parsed["recentProjects"]) {
                if (!item.is_object()) {
                    continue;
                }
                RecentProjectEntry entry;
                entry.path = item.value("path", "");
                if (entry.path.empty()) {
                    continue;
                }
                entry.projectRoot = item.value("projectRoot", "");
                entry.name = item.value("name", std::filesystem::path(entry.path).filename().string());
                entry.ecosystem = item.value("ecosystem", "");
                entry.lastOpenedEpoch = item.value("lastOpenedEpoch", static_cast<std::int64_t>(0));
                prefs_.recentProjects.push_back(std::move(entry));
                if (prefs_.recentProjects.size() >= kMaxRecentProjects) {
                    break;
                }
            }
        }
        return true;
    } catch (const nlohmann::json::exception&) {
        return false;
    }
}

bool UserPreferencesService::save() const {
    nlohmann::json recent = nlohmann::json::array();
    for (const auto& entry : prefs_.recentProjects) {
        recent.push_back({
            {"path", entry.path},
            {"projectRoot", entry.projectRoot},
            {"name", entry.name},
            {"ecosystem", entry.ecosystem},
            {"lastOpenedEpoch", entry.lastOpenedEpoch},
        });
    }

    const nlohmann::json doc{
        {"lastWorkspace", prefs_.lastWorkspace},
        {"lastProjectRoot", prefs_.lastProjectRoot},
        {"reopenLastProject", prefs_.reopenLastProject},
        {"locale", prefs_.locale},
        {"theme", prefs_.theme},
        {"defaultTabSize", prefs_.defaultTabSize},
        {"defaultParallelJobs", prefs_.defaultParallelJobs},
        {"defaultAgentCliCommand", prefs_.defaultAgentCliCommand},
        {"recentProjects", recent},
    };
    return fileSystem_.writeText(configFilePath_, doc.dump(2) + "\n");
}

const UserPreferences& UserPreferencesService::preferences() const noexcept {
    return prefs_;
}

const std::filesystem::path& UserPreferencesService::configFilePath() const noexcept {
    return configFilePath_;
}

void UserPreferencesService::setReopenLastProject(bool reopen) {
    prefs_.reopenLastProject = reopen;
    save();
}

void UserPreferencesService::setLocale(const std::string& locale) {
    if (!locale.empty()) {
        prefs_.locale = locale;
        save();
    }
}

void UserPreferencesService::setTheme(const std::string& theme) {
    if (!theme.empty()) {
        prefs_.theme = theme;
        save();
    }
}

void UserPreferencesService::setDefaultTabSize(int tabSize) {
    prefs_.defaultTabSize = std::clamp(tabSize, 2, 8);
    save();
}

void UserPreferencesService::setDefaultParallelJobs(int jobs) {
    prefs_.defaultParallelJobs = std::clamp(jobs, 1, 32);
    save();
}

void UserPreferencesService::setDefaultAgentCliCommand(const std::string& command) {
    prefs_.defaultAgentCliCommand = command;
    save();
}

void UserPreferencesService::recordProjectOpened(
    const std::filesystem::path& workspacePath,
    const std::string& projectRoot,
    const std::string& projectName,
    const std::string& ecosystem) {
    const std::string normalized = normalizePathKey(workspacePath);
    if (normalized.empty()) {
        return;
    }

    prefs_.lastWorkspace = normalized;
    prefs_.lastProjectRoot = projectRoot == "auto" ? "" : projectRoot;

    prefs_.recentProjects.erase(
        std::remove_if(
            prefs_.recentProjects.begin(),
            prefs_.recentProjects.end(),
            [&](const RecentProjectEntry& e) {
                return normalizePathKey(e.path) == normalized || e.path == normalized;
            }),
        prefs_.recentProjects.end());

    RecentProjectEntry entry;
    entry.path = normalized;
    entry.projectRoot = prefs_.lastProjectRoot;
    entry.name = projectName.empty() ? std::filesystem::path(normalized).filename().string() : projectName;
    entry.ecosystem = ecosystem;
    entry.lastOpenedEpoch = currentEpochSeconds();

    prefs_.recentProjects.insert(prefs_.recentProjects.begin(), std::move(entry));
    if (prefs_.recentProjects.size() > kMaxRecentProjects) {
        prefs_.recentProjects.resize(kMaxRecentProjects);
    }
    save();
}

void UserPreferencesService::removeRecentProject(const std::string& workspacePath) {
    const std::string normalized = normalizePathKey(workspacePath);
    prefs_.recentProjects.erase(
        std::remove_if(
            prefs_.recentProjects.begin(),
            prefs_.recentProjects.end(),
            [&](const RecentProjectEntry& e) {
                return e.path == workspacePath || normalizePathKey(e.path) == normalized;
            }),
        prefs_.recentProjects.end());
    if (prefs_.lastWorkspace == workspacePath || normalizePathKey(prefs_.lastWorkspace) == normalized) {
        prefs_.lastWorkspace = prefs_.recentProjects.empty() ? "" : prefs_.recentProjects.front().path;
        prefs_.lastProjectRoot = prefs_.recentProjects.empty() ? "" : prefs_.recentProjects.front().projectRoot;
    }
    save();
}

}
