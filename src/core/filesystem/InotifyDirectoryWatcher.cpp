#include "synapse/core/filesystem/DirectoryWatcher.hpp"

#include <array>
#include <cerrno>
#include <sys/inotify.h>
#include <unistd.h>
#include <unordered_set>

namespace synapse::core::filesystem {

std::unique_ptr<IDirectoryWatcher> createDefaultDirectoryWatcher() {
    return std::make_unique<InotifyDirectoryWatcher>();
}

InotifyDirectoryWatcher::InotifyDirectoryWatcher() {
    fd_ = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
}

InotifyDirectoryWatcher::~InotifyDirectoryWatcher() {
    clear();
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

void InotifyDirectoryWatcher::clear() {
    if (fd_ >= 0) {
        for (const auto& [wd, path] : watchToPath_) {
            ::inotify_rm_watch(fd_, wd);
        }
    }
    pathToWatch_.clear();
    watchToPath_.clear();
}

void InotifyDirectoryWatcher::syncWatchedDirectories(const std::vector<std::filesystem::path>& directories) {
    if (fd_ < 0) {
        return;
    }

    std::unordered_set<std::string> desired;
    desired.reserve(directories.size());
    for (const auto& dir : directories) {
        std::error_code ec;
        if (!dir.empty() && std::filesystem::is_directory(dir, ec)) {
            desired.insert(dir.generic_string());
        }
    }

    std::vector<std::string> toRemove;
    for (const auto& [path, wd] : pathToWatch_) {
        if (!desired.contains(path)) {
            toRemove.push_back(path);
        }
    }
    for (const auto& path : toRemove) {
        const int wd = pathToWatch_[path];
        ::inotify_rm_watch(fd_, wd);
        watchToPath_.erase(wd);
        pathToWatch_.erase(path);
    }

    constexpr uint32_t kMask =
        IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO |
        IN_DELETE_SELF | IN_MOVE_SELF | IN_ATTRIB | IN_CLOSE_WRITE | IN_MODIFY;

    for (const auto& path : desired) {
        if (pathToWatch_.contains(path)) {
            continue;
        }
        const int wd = ::inotify_add_watch(fd_, path.c_str(), kMask);
        if (wd >= 0) {
            pathToWatch_[path] = wd;
            watchToPath_[wd] = path;
        }
    }
}

bool InotifyDirectoryWatcher::pollChanges() {
    if (fd_ < 0) {
        return false;
    }

    bool changed = false;
    alignas(inotify_event) std::array<char, 8192> buffer{};
    for (;;) {
        const ssize_t len = ::read(fd_, buffer.data(), buffer.size());
        if (len <= 0) {
            if (len < 0 && errno == EINTR) {
                continue;
            }
            break;
        }

        std::size_t offset = 0;
        while (offset < static_cast<std::size_t>(len)) {
            const auto* ev = reinterpret_cast<const inotify_event*>(buffer.data() + offset);
            if (ev->mask & (IN_DELETE_SELF | IN_MOVE_SELF | IN_IGNORED)) {
                if (const auto it = watchToPath_.find(ev->wd); it != watchToPath_.end()) {
                    pathToWatch_.erase(it->second);
                    watchToPath_.erase(it);
                }
            }
            changed = true;
            offset += sizeof(inotify_event) + ev->len;
        }
    }
    return changed;
}

}
