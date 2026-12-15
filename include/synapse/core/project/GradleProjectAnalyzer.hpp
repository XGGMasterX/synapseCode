#pragma once

#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/project/IProjectAnalyzer.hpp"

namespace synapse::core::project {

class GradleProjectAnalyzer final : public IProjectAnalyzer {
public:
    explicit GradleProjectAnalyzer(const filesystem::IFileSystem& fileSystem);

    std::string name() const override;
    bool canAnalyze(const std::filesystem::path& rootPath) const override;
    ProjectMetadata analyze(const std::filesystem::path& rootPath) const override;

private:
    void parseSettingsFile(
        const std::filesystem::path& filePath,
        ProjectMetadata& metadata) const;

    void parseBuildFile(
        const std::filesystem::path& rootPath,
        const std::filesystem::path& filePath,
        ProjectMetadata& metadata,
        bool& hasJava,
        bool& hasKotlin) const;

    const filesystem::IFileSystem& fileSystem_;
};

}
