#include "synapse/core/filesystem/DirectoryWatcher.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <unordered_set>

namespace synapse::core::filesystem {

std::unique_ptr<IDirectoryWatcher> createDefaultDirectoryWatcher() {
    return std::make_unique<Win32DirectoryWatcher>();
}

Win32DirectoryWatcher::~Win32DirectoryWatcher() {
    clear();
}

void Win32DirectoryWatcher::clear() {
    for (const auto& [path, rawHandle] : pathToHandle_) {
        if (rawHandle != nullptr && rawHandle != INVALID_HANDLE_VALUE) {
            ::FindCloseChangeNotification(static_cast<HANDLE>(rawHandle));
        }
    }
    pathToHandle_.clear();
}

void Win32DirectoryWatcher::syncWatchedDirectories(const std::vector<std::filesystem::path>& directories) {
    std::unordered_set<std::string> desired;
    desired.reserve(directories.size());
    for (const auto& dir : directories) {
        std::error_code ec;
        if (!dir.empty() && std::filesystem::is_directory(dir, ec)) {
            desired.insert(dir.generic_string());
        }
        if (desired.size() >= MAXIMUM_WAIT_OBJECTS) {
            break;
        }
    }

    std::vector<std::string> toRemove;
    for (const auto& [path, rawHandle] : pathToHandle_) {
        if (!desired.contains(path)) {
            toRemove.push_back(path);
        }
    }
    for (const auto& path : toRemove) {
        void* rawHandle = pathToHandle_[path];
        if (rawHandle != nullptr && rawHandle != INVALID_HANDLE_VALUE) {
            ::FindCloseChangeNotification(static_cast<HANDLE>(rawHandle));
        }
        pathToHandle_.erase(path);
    }

    constexpr DWORD kFilter =
        FILE_NOTIFY_CHANGE_FILE_NAME |
        FILE_NOTIFY_CHANGE_DIR_NAME |
        FILE_NOTIFY_CHANGE_ATTRIBUTES |
        FILE_NOTIFY_CHANGE_SIZE |
        FILE_NOTIFY_CHANGE_LAST_WRITE;

    for (const auto& path : desired) {
        if (pathToHandle_.contains(path) || pathToHandle_.size() >= MAXIMUM_WAIT_OBJECTS) {
            continue;
        }
        const std::filesystem::path fsPath(path);
        HANDLE handle = ::FindFirstChangeNotificationW(fsPath.c_str(), FALSE, kFilter);
        if (handle != INVALID_HANDLE_VALUE && handle != nullptr) {
            pathToHandle_[path] = handle;
        }
    }
}

bool Win32DirectoryWatcher::pollChanges() {
    if (pathToHandle_.empty()) {
        return false;
    }

    std::vector<HANDLE> handles;
    handles.reserve(pathToHandle_.size());
    for (const auto& [path, rawHandle] : pathToHandle_) {
        handles.push_back(static_cast<HANDLE>(rawHandle));
    }

    bool changed = false;
    const DWORD waitRes = ::WaitForMultipleObjects(
        static_cast<DWORD>(handles.size()), handles.data(), FALSE, 0);
    if (waitRes >= WAIT_OBJECT_0 && waitRes < WAIT_OBJECT_0 + handles.size()) {
        changed = true;
        for (HANDLE h : handles) {
            if (::WaitForSingleObject(h, 0) == WAIT_OBJECT_0) {
                ::FindNextChangeNotification(h);
            }
        }
    }
    return changed;
}

}
