#pragma once

#include "synapse/core/filesystem/IFileSystem.hpp"

#include <unordered_set>

namespace synapse::core::filesystem {

class LocalFileSystem final : public IFileSystem {
public:
    LocalFileSystem();

    bool exists(const std::filesystem::path& path) const override;
    bool isDirectory(const std::filesystem::path& path) const override;
    bool isRegularFile(const std::filesystem::path& path) const override;
    std::optional<std::string> readText(const std::filesystem::path& path) const override;
    bool writeText(const std::filesystem::path& path, const std::string& content) const override;
    bool createDirectories(const std::filesystem::path& path) const override;
    bool renameEntry(
        const std::filesystem::path& from,
        const std::filesystem::path& to) const override;
    bool removeEntry(const std::filesystem::path& path) const override;
    FileEntry listTree(const std::filesystem::path& root, std::size_t maxDepth = 8) const override;
    std::vector<FileEntry> listDirectory(
        const std::filesystem::path& dir,
        bool hideGitInternal = true) const override;
    std::vector<std::filesystem::path> listFilesRecursive(
        const std::filesystem::path& root,
        std::size_t maxDepth = 8) const override;

    bool shouldIgnore(const std::string& entryName) const;

private:
    FileEntry scanDirectory(
        const std::filesystem::path& dir,
        std::size_t currentDepth,
        std::size_t maxDepth) const;

    void collectFiles(
        const std::filesystem::path& dir,
        std::size_t currentDepth,
        std::size_t maxDepth,
        std::vector<std::filesystem::path>& out) const;

    std::unordered_set<std::string> ignoredNames_;
};

}
