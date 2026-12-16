#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace synapse::core::filesystem {

class IDirectoryWatcher {
public:
    virtual ~IDirectoryWatcher() = default;

    virtual void syncWatchedDirectories(const std::vector<std::filesystem::path>& directories) = 0;
    virtual bool pollChanges() = 0;
    virtual void clear() = 0;
};

#ifdef _WIN32
class Win32DirectoryWatcher final : public IDirectoryWatcher {
public:
    Win32DirectoryWatcher() = default;
    ~Win32DirectoryWatcher() override;

    Win32DirectoryWatcher(const Win32DirectoryWatcher&) = delete;
    Win32DirectoryWatcher& operator=(const Win32DirectoryWatcher&) = delete;

    void syncWatchedDirectories(const std::vector<std::filesystem::path>& directories) override;
    bool pollChanges() override;
    void clear() override;

private:
    std::unordered_map<std::string, void*> pathToHandle_;
};
#else
class InotifyDirectoryWatcher final : public IDirectoryWatcher {
public:
    InotifyDirectoryWatcher();
    ~InotifyDirectoryWatcher() override;

    InotifyDirectoryWatcher(const InotifyDirectoryWatcher&) = delete;
    InotifyDirectoryWatcher& operator=(const InotifyDirectoryWatcher&) = delete;

    void syncWatchedDirectories(const std::vector<std::filesystem::path>& directories) override;
    bool pollChanges() override;
    void clear() override;

private:
    int fd_{-1};
    std::unordered_map<std::string, int> pathToWatch_;
    std::unordered_map<int, std::string> watchToPath_;
};
#endif

std::unique_ptr<IDirectoryWatcher> createDefaultDirectoryWatcher();

}
