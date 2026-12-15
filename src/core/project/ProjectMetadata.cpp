#include "synapse/core/project/ProjectMetadata.hpp"

namespace synapse::core::project {

std::string toString(ProjectEcosystem ecosystem) {
    switch (ecosystem) {
        case ProjectEcosystem::Cpp:
            return "C++";
        case ProjectEcosystem::Java:
            return "Java";
        case ProjectEcosystem::Kotlin:
            return "Kotlin";
        case ProjectEcosystem::Mixed:
            return "Mixed";
        case ProjectEcosystem::Unknown:
        default:
            return "Unknown";
    }
}

std::string toString(BuildSystem buildSystem) {
    switch (buildSystem) {
        case BuildSystem::CMake:
            return "CMake";
        case BuildSystem::Gradle:
            return "Gradle";
        case BuildSystem::Mixed:
            return "Mixed";
        case BuildSystem::Unknown:
        default:
            return "Unknown";
    }
}

nlohmann::json ProjectMetadata::toJson() const {
    nlohmann::json targetsJson = nlohmann::json::array();
    for (const auto& target : targets) {
        targetsJson.push_back({
            {"name", target.name},
            {"kind", target.kind},
            {"definedIn", target.definedIn},
        });
    }

    nlohmann::json depsJson = nlohmann::json::array();
    for (const auto& dep : dependencies) {
        depsJson.push_back({
            {"name", dep.name},
            {"scope", dep.scope},
            {"version", dep.version},
        });
    }

    return nlohmann::json{
        {"rootPath", rootPath.string()},
        {"projectName", projectName},
        {"version", version},
        {"ecosystem", toString(ecosystem)},
        {"buildSystem", toString(buildSystem)},
        {"languageStandard", languageStandard},
        {"buildFiles", buildFiles},
        {"sourceRoots", sourceRoots},
        {"modules", modules},
        {"targets", targetsJson},
        {"dependencies", depsJson},
        {"presets", presets},
    };
}

}
