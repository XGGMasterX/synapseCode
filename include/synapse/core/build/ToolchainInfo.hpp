#pragma once

#include "synapse/core/project/ProjectMetadata.hpp"

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace synapse::core::build {

struct ToolchainInfo {
    project::BuildSystem buildSystem{project::BuildSystem::Unknown};
    std::string detectedCompiler;
    std::string detectedGenerator;
    std::string detectedJdk;
    std::string buildToolExecutable;
    std::string activePreset;
    std::string source;
    std::vector<std::string> availableCompilers;
    std::vector<std::string> availableGenerators;
    std::vector<std::string> availableJdks;

    nlohmann::json toJson() const {
        return nlohmann::json{
            {"buildSystem", project::toString(buildSystem)},
            {"detectedCompiler", detectedCompiler},
            {"detectedGenerator", detectedGenerator},
            {"detectedJdk", detectedJdk},
            {"buildToolExecutable", buildToolExecutable},
            {"activePreset", activePreset},
            {"source", source},
            {"availableCompilers", availableCompilers},
            {"availableGenerators", availableGenerators},
            {"availableJdks", availableJdks},
        };
    }
};

}
