#pragma once

#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/project/WorkspaceConfig.hpp"

#include <filesystem>
#include <string>

namespace synapse::core::project {

struct ScaffoldResult {
    bool ok{false};
    bool createdNew{false};
    std::filesystem::path targetFile;
    std::string message;
};

class ProjectScaffolderService {
public:
    explicit ProjectScaffolderService(const filesystem::IFileSystem& fileSystem);

    ScaffoldResult syncOrCreateCMake(
        const std::filesystem::path& projectRoot,
        const std::string& projectName,
        const WorkspaceConfig& config,
        int cxxStandard = 20) const;

    ScaffoldResult createGradleKotlin(
        const std::filesystem::path& projectRoot,
        const std::string& projectName,
        int jvmVersion = 21) const;

private:
    const filesystem::IFileSystem& fileSystem_;
};

}
