#include "synapse/core/project/ProjectScaffolderService.hpp"

#include <algorithm>
#include <sstream>

namespace synapse::core::project {

namespace {

std::string sanitizeTargetName(std::string raw) {
    std::string out;
    for (char c : raw) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            out.push_back(c);
        } else if (c == ' ') {
            out.push_back('_');
        }
    }
    return out.empty() ? "app" : out;
}

std::string deriveRuntimeOutputDir(const std::filesystem::path& projectRoot, const WorkspaceConfig& config) {
    if (config.executablePath.empty()) {
        return {};
    }
    std::filesystem::path exePath(config.executablePath);
    if (!exePath.has_parent_path()) {
        return {};
    }
    std::filesystem::path parent = exePath.parent_path();
    if (!parent.is_absolute()) {
        const std::string buildDir = config.buildDirectory.empty() ? "build" : config.buildDirectory;
        std::string pStr = parent.generic_string();
        if (pStr == buildDir) {
            return "${CMAKE_BINARY_DIR}";
        }
        const std::string buildPrefix = buildDir + "/";
        if (pStr.rfind(buildPrefix, 0) == 0) {
            return "${CMAKE_BINARY_DIR}/" + pStr.substr(buildPrefix.size());
        }
        return "${CMAKE_CURRENT_SOURCE_DIR}/" + pStr;
    }
    std::error_code ec;
    const auto rel = std::filesystem::relative(parent, projectRoot, ec);
    if (!ec && !rel.empty() && rel.generic_string().rfind("..", 0) != 0) {
        return "${CMAKE_CURRENT_SOURCE_DIR}/" + rel.generic_string();
    }
    return parent.generic_string();
}

}

ProjectScaffolderService::ProjectScaffolderService(const filesystem::IFileSystem& fileSystem)
    : fileSystem_(fileSystem) {}

ScaffoldResult ProjectScaffolderService::syncOrCreateCMake(
    const std::filesystem::path& projectRoot,
    const std::string& projectName,
    const WorkspaceConfig& config,
    int cxxStandard) const {
    if (projectRoot.empty() || !fileSystem_.isDirectory(projectRoot)) {
        return ScaffoldResult{false, false, {}, "Invalid project root directory"};
    }

    const std::filesystem::path cmakePath = projectRoot / "CMakeLists.txt";
    const std::string proj = sanitizeTargetName(
        projectName.empty() ? projectRoot.filename().string() : projectName);
    const std::string targetName = sanitizeTargetName(
        !config.activeTarget.empty()
            ? config.activeTarget
            : (!config.executableName.empty() ? config.executableName : proj));
    const std::string outputName = config.executableName.empty() ? targetName : config.executableName;
    const std::string runtimeDir = deriveRuntimeOutputDir(projectRoot, config);

    if (!fileSystem_.isRegularFile(cmakePath)) {
        std::vector<std::string> sources;
        for (const auto& file : fileSystem_.listFilesRecursive(projectRoot, 4)) {
            const auto ext = file.extension().string();
            if (ext == ".cpp" || ext == ".cc" || ext == ".cxx" || ext == ".c") {
                std::error_code ec;
                const auto rel = std::filesystem::relative(file, projectRoot, ec);
                if (!ec) {
                    sources.push_back(rel.generic_string());
                }
            }
        }
        if (sources.empty()) {
            sources.push_back("src/main.cpp");
        }

        std::ostringstream out;
        out << "cmake_minimum_required(VERSION 3.24)\n";
        out << "project(" << proj << " VERSION 0.1.0 LANGUAGES CXX)\n\n";
        out << "set(CMAKE_CXX_STANDARD " << std::clamp(cxxStandard, 11, 23) << ")\n";
        out << "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n";
        out << "set(CMAKE_CXX_EXTENSIONS OFF)\n\n";
        out << "add_executable(" << targetName << "\n";
        for (const auto& src : sources) {
            out << "    " << src << "\n";
        }
        out << ")\n";

        if (fileSystem_.isDirectory(projectRoot / "include")) {
            out << "\ntarget_include_directories(" << targetName
                << " PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)\n";
        }

        if (outputName != targetName || !runtimeDir.empty()) {
            out << "\n# SYNAPSE_OUTPUT_BEGIN\n";
            out << "set_target_properties(" << targetName << " PROPERTIES\n";
            out << "    OUTPUT_NAME \"" << outputName << "\"\n";
            if (!runtimeDir.empty()) {
                out << "    RUNTIME_OUTPUT_DIRECTORY \"" << runtimeDir << "\"\n";
            }
            out << ")\n";
            out << "# SYNAPSE_OUTPUT_END\n";
        }

        if (!fileSystem_.writeText(cmakePath, out.str())) {
            return ScaffoldResult{false, false, cmakePath, "Failed to write CMakeLists.txt"};
        }
        return ScaffoldResult{true, true, cmakePath, "Created CMakeLists.txt for target " + targetName};
    }

    const auto existingOpt = fileSystem_.readText(cmakePath);
    if (!existingOpt.has_value()) {
        return ScaffoldResult{false, false, cmakePath, "Failed to read existing CMakeLists.txt"};
    }

    std::ostringstream block;
    block << "# SYNAPSE_OUTPUT_BEGIN\n";
    block << "if(TARGET " << targetName << ")\n";
    block << "    set_target_properties(" << targetName << " PROPERTIES\n";
    block << "        OUTPUT_NAME \"" << outputName << "\"\n";
    if (!runtimeDir.empty()) {
        block << "        RUNTIME_OUTPUT_DIRECTORY \"" << runtimeDir << "\"\n";
    }
    block << "    )\n";
    block << "endif()\n";
    block << "# SYNAPSE_OUTPUT_END";

    std::string updated = *existingOpt;
    const std::string beginMarker = "# SYNAPSE_OUTPUT_BEGIN";
    const std::string endMarker = "# SYNAPSE_OUTPUT_END";
    const std::size_t bPos = updated.find(beginMarker);
    const std::size_t ePos = updated.find(endMarker);

    if (bPos != std::string::npos && ePos != std::string::npos && ePos > bPos) {
        updated.replace(bPos, (ePos + endMarker.size()) - bPos, block.str());
    } else {
        if (!updated.empty() && updated.back() != '\n') {
            updated.push_back('\n');
        }
        updated += "\n" + block.str() + "\n";
    }

    if (!fileSystem_.writeText(cmakePath, updated)) {
        return ScaffoldResult{false, false, cmakePath, "Failed to update CMakeLists.txt"};
    }
    return ScaffoldResult{true, false, cmakePath, "Synced executable output settings in CMakeLists.txt"};
}

ScaffoldResult ProjectScaffolderService::createGradleKotlin(
    const std::filesystem::path& projectRoot,
    const std::string& projectName,
    int jvmVersion) const {
    if (projectRoot.empty() || !fileSystem_.isDirectory(projectRoot)) {
        return ScaffoldResult{false, false, {}, "Invalid project root directory"};
    }

    const std::string proj = sanitizeTargetName(
        projectName.empty() ? projectRoot.filename().string() : projectName);
    const auto settingsPath = projectRoot / "settings.gradle.kts";
    const auto buildPath = projectRoot / "build.gradle.kts";

    if (!fileSystem_.isRegularFile(settingsPath)) {
        fileSystem_.writeText(settingsPath, "rootProject.name = \"" + proj + "\"\n");
    }

    std::ostringstream build;
    build << "plugins {\n";
    build << "    kotlin(\"jvm\") version \"2.0.21\"\n";
    build << "    application\n";
    build << "}\n\n";
    build << "repositories {\n";
    build << "    mavenCentral()\n";
    build << "}\n\n";
    build << "kotlin {\n";
    build << "    jvmToolchain(" << std::clamp(jvmVersion, 11, 25) << ")\n";
    build << "}\n\n";
    build << "application {\n";
    build << "    mainClass.set(\"MainKt\")\n";
    build << "}\n";

    if (!fileSystem_.writeText(buildPath, build.str())) {
        return ScaffoldResult{false, false, buildPath, "Failed to write build.gradle.kts"};
    }
    return ScaffoldResult{true, true, buildPath, "Created Gradle Kotlin build configuration"};
}

}
