#include "synapse/core/platform/PlatformUtils.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <limits.h>
#include <unistd.h>
#endif

namespace synapse::core::platform {

namespace {

#ifdef _WIN32
std::string toLowerCopy(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}
#endif

}

std::filesystem::path currentExecutablePath() {
#ifdef _WIN32
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;) {
        const DWORD len = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (len == 0) {
            return {};
        }
        if (len < buffer.size()) {
            buffer.resize(len);
            return std::filesystem::path(buffer);
        }
        buffer.resize(buffer.size() * 2);
    }
#else
    std::string buffer(PATH_MAX, '\0');
    const ssize_t len = ::readlink("/proc/self/exe", buffer.data(), buffer.size() - 1);
    if (len <= 0) {
        return {};
    }
    buffer.resize(static_cast<std::size_t>(len));
    return std::filesystem::path(buffer);
#endif
}

std::filesystem::path resolveResourcesDirectory() {
    std::error_code ec;
    std::vector<std::filesystem::path> candidates;

    const auto exePath = currentExecutablePath();
    if (!exePath.empty()) {
        const auto exeDir = exePath.parent_path();
        candidates.push_back(exeDir / "resources");
        candidates.push_back(exeDir.parent_path() / "resources");
        candidates.push_back(exeDir.parent_path() / "share" / "synapsecode" / "resources");
        candidates.push_back(exeDir.parent_path().parent_path() / "resources");
    }

    const auto cwd = std::filesystem::current_path(ec);
    if (!ec && !cwd.empty()) {
        candidates.push_back(cwd / "resources");
        candidates.push_back(cwd / "build" / "resources");
        candidates.push_back(cwd.parent_path() / "resources");
        candidates.push_back(cwd.parent_path().parent_path() / "resources");
    }

#ifndef _WIN32
    candidates.push_back("/usr/local/share/synapsecode/resources");
    candidates.push_back("/usr/share/synapsecode/resources");
#endif

    for (const auto& candidate : candidates) {
        if (std::filesystem::is_directory(candidate / "i18n", ec)) {
            return candidate;
        }
    }
    return cwd / "resources";
}

bool isExecutableFile(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return false;
    }
#ifdef _WIN32
    const std::string ext = toLowerCopy(path.extension().string());
    return ext == ".exe" || ext == ".bat" || ext == ".cmd" || ext == ".com";
#else
    return ::access(path.c_str(), X_OK) == 0;
#endif
}

std::string findExecutableInPath(const std::string& name) {
    if (name.empty()) {
        return {};
    }
    const char* pathEnv = std::getenv("PATH");
    if (pathEnv == nullptr || pathEnv[0] == '\0') {
        return {};
    }

#ifdef _WIN32
    constexpr char kPathSep = ';';
    const std::vector<std::string> extensions = {"", ".exe", ".cmd", ".bat", ".com"};
#else
    constexpr char kPathSep = ':';
    const std::vector<std::string> extensions = {""};
#endif

    std::istringstream ss(pathEnv);
    std::string dir;
    while (std::getline(ss, dir, kPathSep)) {
        if (dir.empty()) {
            continue;
        }
        for (const auto& ext : extensions) {
            const std::filesystem::path candidate = std::filesystem::path(dir) / (name + ext);
            if (isExecutableFile(candidate)) {
                return candidate.string();
            }
        }
    }
    return {};
}

std::filesystem::path homeDirectory() {
#ifdef _WIN32
    if (const char* userProfile = std::getenv("USERPROFILE"); userProfile != nullptr && userProfile[0] != '\0') {
        return std::filesystem::path(userProfile);
    }
    const char* drive = std::getenv("HOMEDRIVE");
    const char* path = std::getenv("HOMEPATH");
    if (drive != nullptr && path != nullptr) {
        return std::filesystem::path(std::string(drive) + path);
    }
    return {};
#else
    if (const char* home = std::getenv("HOME"); home != nullptr && home[0] != '\0') {
        return std::filesystem::path(home);
    }
    return {};
#endif
}

std::filesystem::path userConfigDirectory() {
#ifdef _WIN32
    if (const char* appData = std::getenv("APPDATA"); appData != nullptr && appData[0] != '\0') {
        return std::filesystem::path(appData) / "SynapseCode";
    }
    const auto home = homeDirectory();
    return home.empty() ? std::filesystem::path(".synapsecode") : (home / ".synapsecode");
#else
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg != nullptr && xdg[0] != '\0') {
        return std::filesystem::path(xdg) / "synapsecode";
    }
    const auto home = homeDirectory();
    return home.empty() ? std::filesystem::path(".synapsecode") : (home / ".config" / "synapsecode");
#endif
}

std::string sharedLibraryExtension() {
#ifdef _WIN32
    return ".dll";
#else
    return ".so";
#endif
}

std::string gradleWrapperName() {
#ifdef _WIN32
    return "gradlew.bat";
#else
    return "gradlew";
#endif
}

std::string executableSuffix() {
#ifdef _WIN32
    return ".exe";
#else
    return "";
#endif
}

}
