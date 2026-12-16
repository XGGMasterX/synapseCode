#pragma once

#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/project/IProjectAnalyzer.hpp"

#include <string>
#include <unordered_map>

namespace synapse::core::project {

class CMakeProjectAnalyzer final : public IProjectAnalyzer {
public:
    explicit CMakeProjectAnalyzer(const filesystem::IFileSystem& fileSystem);

    std::string name() const override;
    bool canAnalyze(const std::filesystem::path& rootPath) const override;
    ProjectMetadata analyze(const std::filesystem::path& rootPath) const override;

private:
    void parseCMakeFile(
        const std::filesystem::path& rootPath,
        const std::filesystem::path& filePath,
        ProjectMetadata& metadata,
        std::unordered_map<std::string, std::string>& variables) const;

    void parsePresets(const std::filesystem::path& rootPath, ProjectMetadata& metadata) const;

    const filesystem::IFileSystem& fileSystem_;
};

}
