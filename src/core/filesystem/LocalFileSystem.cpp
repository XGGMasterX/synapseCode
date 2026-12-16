#include "synapse/core/filesystem/LocalFileSystem.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace synapse::core::filesystem {

namespace {

bool lessCaseInsensitive(const std::string& lhs, const std::string& rhs) {
    const std::size_t n = std::min(lhs.size(), rhs.size());
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char a = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(lhs[i])));
        const unsigned char b = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(rhs[i])));
        if (a != b) {
            return a < b;
        }
    }
    if (lhs.size() != rhs.size()) {
        return lhs.size() < rhs.size();
    }
    return lhs < rhs;
}

}

LocalFileSystem::LocalFileSystem()
    : ignoredNames_{
          ".git",
          ".local",
          ".gradle",
          ".idea",
          ".vscode",
          ".cache",
          "build",
          "out",
          "target",
          "node_modules",
          "__pycache__"} {}

bool LocalFileSystem::exists(const std::filesystem::path& path) const {
    std::error_code ec;
    return std::filesystem::exists(path, ec);
}

bool LocalFileSystem::isDirectory(const std::filesystem::path& path) const {
    std::error_code ec;
    return std::filesystem::is_directory(path, ec);
}

bool LocalFileSystem::isRegularFile(const std::filesystem::path& path) const {
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec);
}

std::optional<std::string> LocalFileSystem::readText(const std::filesystem::path& path) const {
    std::ifstream stream(path, std::ios::in | std::ios::binary);
    if (!stream.is_open()) {
        return std::nullopt;
    }
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

bool LocalFileSystem::writeText(const std::filesystem::path& path, const std::string& content) const {
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream stream(path, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!stream.is_open()) {
        return false;
    }
    stream.write(content.data(), static_cast<std::streamsize>(content.size()));
    return stream.good();
}

bool LocalFileSystem::createDirectories(const std::filesystem::path& path) const {
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) {
        return std::filesystem::is_directory(path, ec);
    }
    return std::filesystem::create_directories(path, ec);
}

bool LocalFileSystem::renameEntry(
    const std::filesystem::path& from,
    const std::filesystem::path& to) const {
    if (from.empty() || to.empty() || from == to) {
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::exists(from, ec) || ec) {
        return false;
    }
    if (std::filesystem::exists(to, ec) && !ec) {
        std::error_code eqEc;
        const bool sameFile = std::filesystem::equivalent(from, to, eqEc);
        if (eqEc || !sameFile) {
            return false;
        }
    }
    if (to.has_parent_path()) {
        std::filesystem::create_directories(to.parent_path(), ec);
        if (ec) {
            return false;
        }
    }
    std::filesystem::rename(from, to, ec);
    return !ec;
}

bool LocalFileSystem::removeEntry(const std::filesystem::path& path) const {
    if (path.empty()) {
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) {
        return false;
    }
    const auto removed = std::filesystem::remove_all(path, ec);
    return !ec && removed > 0;
}

bool LocalFileSystem::shouldIgnore(const std::string& entryName) const {
    if (ignoredNames_.contains(entryName)) {
        return true;
    }
    if (entryName.rfind("cmake-build-", 0) == 0) {
        return true;
    }
    return false;
}

FileEntry LocalFileSystem::listTree(const std::filesystem::path& root, std::size_t maxDepth) const {
    return scanDirectory(root, 0, maxDepth);
}

std::vector<FileEntry> LocalFileSystem::listDirectory(
    const std::filesystem::path& dir,
    bool hideGitInternal) const {
    std::vector<FileEntry> entries;
    if (!isDirectory(dir)) {
        return entries;
    }

    std::error_code ec;
    for (auto it = std::filesystem::directory_iterator(
             dir, std::filesystem::directory_options::skip_permission_denied, ec);
         !ec && it != std::filesystem::directory_iterator();
         it.increment(ec)) {
        const auto& entry = *it;
        const std::string name = entry.path().filename().string();
        if (hideGitInternal && name == ".git") {
            continue;
        }

        std::error_code statusEc;
        const bool isDir = entry.is_directory(statusEc);
        if (statusEc) {
            continue;
        }

        FileEntry item;
        item.path = entry.path();
        item.name = name;
        item.isDirectory = isDir;
        if (!isDir) {
            std::error_code sizeEc;
            item.sizeBytes = entry.file_size(sizeEc);
            if (sizeEc) {
                item.sizeBytes = 0;
            }
        }
        entries.push_back(std::move(item));
    }

    std::sort(entries.begin(), entries.end(),
              [](const FileEntry& lhs, const FileEntry& rhs) {
                  if (lhs.isDirectory != rhs.isDirectory) {
                      return lhs.isDirectory > rhs.isDirectory;
                  }
                  return lessCaseInsensitive(lhs.name, rhs.name);
              });

    return entries;
}

FileEntry LocalFileSystem::scanDirectory(
    const std::filesystem::path& dir,
    std::size_t currentDepth,
    std::size_t maxDepth) const {
    FileEntry rootEntry;
    rootEntry.path = dir;
    rootEntry.name = dir.filename().string();
    if (rootEntry.name.empty()) {
        rootEntry.name = dir.string();
    }
    rootEntry.isDirectory = isDirectory(dir);

    if (!rootEntry.isDirectory || currentDepth >= maxDepth) {
        return rootEntry;
    }

    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) {
            break;
        }
        const std::string name = entry.path().filename().string();
        if (shouldIgnore(name)) {
            continue;
        }

        std::error_code statusEc;
        if (entry.is_directory(statusEc)) {
            rootEntry.children.push_back(scanDirectory(entry.path(), currentDepth + 1, maxDepth));
        } else if (entry.is_regular_file(statusEc)) {
            FileEntry child;
            child.path = entry.path();
            child.name = name;
            child.isDirectory = false;
            child.sizeBytes = entry.file_size(statusEc);
            rootEntry.children.push_back(std::move(child));
        }
    }

    std::sort(rootEntry.children.begin(), rootEntry.children.end(),
              [](const FileEntry& lhs, const FileEntry& rhs) {
                  if (lhs.isDirectory != rhs.isDirectory) {
                      return lhs.isDirectory > rhs.isDirectory;
                  }
                  return lhs.name < rhs.name;
              });

    return rootEntry;
}

std::vector<std::filesystem::path> LocalFileSystem::listFilesRecursive(
    const std::filesystem::path& root,
    std::size_t maxDepth) const {
    std::vector<std::filesystem::path> files;
    collectFiles(root, 0, maxDepth, files);
    std::sort(files.begin(), files.end());
    return files;
}

void LocalFileSystem::collectFiles(
    const std::filesystem::path& dir,
    std::size_t currentDepth,
    std::size_t maxDepth,
    std::vector<std::filesystem::path>& out) const {
    if (!isDirectory(dir) || currentDepth >= maxDepth) {
        return;
    }
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) {
            break;
        }
        const std::string name = entry.path().filename().string();
        if (shouldIgnore(name)) {
            continue;
        }
        std::error_code statusEc;
        if (entry.is_directory(statusEc)) {
            collectFiles(entry.path(), currentDepth + 1, maxDepth, out);
        } else if (entry.is_regular_file(statusEc)) {
            out.push_back(entry.path());
        }
    }
}

}
