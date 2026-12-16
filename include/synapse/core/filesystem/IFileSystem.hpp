#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace synapse::core::filesystem {

struct FileEntry {
    std::filesystem::path path;
    std::string name;
    bool isDirectory{false};
    std::uintmax_t sizeBytes{0};
    std::vector<FileEntry> children;
};

class IFileSystem {
public:
    virtual ~IFileSystem() = default;

    virtual bool exists(const std::filesystem::path& path) const = 0;
    virtual bool isDirectory(const std::filesystem::path& path) const = 0;
    virtual bool isRegularFile(const std::filesystem::path& path) const = 0;
    virtual std::optional<std::string> readText(const std::filesystem::path& path) const = 0;
    virtual bool writeText(const std::filesystem::path& path, const std::string& content) const = 0;
    virtual bool createDirectories(const std::filesystem::path& path) const = 0;
    virtual bool renameEntry(
        const std::filesystem::path& from,
        const std::filesystem::path& to) const = 0;
    virtual bool removeEntry(const std::filesystem::path& path) const = 0;
    virtual FileEntry listTree(const std::filesystem::path& root, std::size_t maxDepth = 8) const = 0;
    virtual std::vector<FileEntry> listDirectory(
        const std::filesystem::path& dir,
        bool hideGitInternal = true) const = 0;
    virtual std::vector<std::filesystem::path> listFilesRecursive(
        const std::filesystem::path& root,
        std::size_t maxDepth = 8) const = 0;
};

}
