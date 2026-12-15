#pragma once

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace synapse::core::project {

enum class ProjectEcosystem {
    Unknown,
    Cpp,
    Java,
    Kotlin,
    Mixed
};

enum class BuildSystem {
    Unknown,
    CMake,
    Gradle,
    Mixed
};

struct BuildTarget {
    std::string name;
    std::string kind;
    std::string definedIn;
};

struct ProjectDependency {
    std::string name;
    std::string scope;
    std::string version;
};

struct ProjectMetadata {
    std::filesystem::path rootPath;
    std::string projectName;
    std::string version;
    ProjectEcosystem ecosystem{ProjectEcosystem::Unknown};
    BuildSystem buildSystem{BuildSystem::Unknown};
    std::string languageStandard;
    std::vector<std::string> buildFiles;
    std::vector<std::string> sourceRoots;
    std::vector<std::string> modules;
    std::vector<BuildTarget> targets;
    std::vector<ProjectDependency> dependencies;
    std::vector<std::string> presets;

    nlohmann::json toJson() const;
};

std::string toString(ProjectEcosystem ecosystem);
std::string toString(BuildSystem buildSystem);

}
