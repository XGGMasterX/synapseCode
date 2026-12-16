#include "synapse/core/build/ToolchainDetectors.hpp"
#include "synapse/core/platform/PlatformUtils.hpp"

#include <algorithm>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <sstream>

namespace synapse::core::build {

namespace {

void appendUnique(std::vector<std::string>& vec, const std::string& val) {
    if (!val.empty() && std::find(vec.begin(), vec.end(), val) == vec.end()) {
        vec.push_back(val);
    }
}

std::vector<std::string> discoverHostJdks() {
    std::vector<std::string> jdks;
    if (const char* javaHome = std::getenv("JAVA_HOME"); javaHome != nullptr && javaHome[0] != '\0') {
        std::error_code ec;
        if (std::filesystem::is_directory(javaHome, ec)) {
            appendUnique(jdks, javaHome);
        }
    }

    std::vector<std::filesystem::path> scanRoots;
#ifdef _WIN32
    scanRoots.emplace_back("C:/Program Files/Java");
    scanRoots.emplace_back("C:/Program Files/Eclipse Adoptium");
    scanRoots.emplace_back("C:/Program Files/Microsoft");
    scanRoots.emplace_back("C:/Program Files/Zulu");
    const std::string javaExe = "java.exe";
#else
    scanRoots.emplace_back("/usr/lib/jvm");
    const std::string javaExe = "java";
#endif
    if (const auto home = platform::homeDirectory(); !home.empty()) {
        scanRoots.push_back(home / ".sdkman" / "candidates" / "java");
        scanRoots.push_back(home / ".jdks");
    }

    for (const auto& root : scanRoots) {
        std::error_code ec;
        if (!std::filesystem::is_directory(root, ec)) {
            continue;
        }
        for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
            if (ec) {
                break;
            }
            std::error_code stEc;
            if (entry.is_directory(stEc) &&
                std::filesystem::is_regular_file(entry.path() / "bin" / javaExe, stEc)) {
                appendUnique(jdks, entry.path().string());
            }
        }
    }
    std::sort(jdks.begin(), jdks.end());
    return jdks;
}

}

CMakeToolchainDetector::CMakeToolchainDetector(const filesystem::IFileSystem& fileSystem)
    : fileSystem_(fileSystem) {}

bool CMakeToolchainDetector::supports(const project::ProjectMetadata& metadata) const {
    return metadata.buildSystem == project::BuildSystem::CMake ||
           metadata.buildSystem == project::BuildSystem::Mixed;
}

void CMakeToolchainDetector::parseCMakeCache(const std::string& cacheText, ToolchainInfo& info) {
    std::istringstream stream(cacheText);
    std::string line;
    while (std::getline(stream, line)) {
        if (line.empty() || line[0] == '#' || line.rfind("//", 0) == 0) {
            continue;
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string keyPart = line.substr(0, eq);
        const std::string valPart = line.substr(eq + 1);
        const std::size_t colon = keyPart.find(':');
        const std::string key = (colon == std::string::npos) ? keyPart : keyPart.substr(0, colon);

        if (key == "CMAKE_CXX_COMPILER" && !valPart.empty()) {
            info.detectedCompiler = valPart;
            info.source = "CMakeCache.txt";
        } else if (key == "CMAKE_GENERATOR" && !valPart.empty()) {
            info.detectedGenerator = valPart;
        }
    }
}

void CMakeToolchainDetector::parsePresetsToolchain(
    const std::string& presetsJson,
    const std::string& requestedPreset,
    ToolchainInfo& info) {
    try {
        const auto parsed = nlohmann::json::parse(presetsJson);
        if (!parsed.contains("configurePresets") || !parsed["configurePresets"].is_array()) {
            return;
        }
        const nlohmann::json* chosen = nullptr;
        for (const auto& preset : parsed["configurePresets"]) {
            if (!preset.is_object()) {
                continue;
            }
            const std::string name = preset.value("name", "");
            if (!requestedPreset.empty() && name == requestedPreset) {
                chosen = &preset;
                break;
            }
            if (chosen == nullptr && !preset.value("hidden", false)) {
                chosen = &preset;
            }
        }
        if (chosen == nullptr) {
            return;
        }
        info.activePreset = chosen->value("name", "");
        if (chosen->contains("generator") && (*chosen)["generator"].is_string()) {
            info.detectedGenerator = (*chosen)["generator"].get<std::string>();
            info.source = "CMakePresets.json";
        }
        if (chosen->contains("cacheVariables") && (*chosen)["cacheVariables"].is_object()) {
            const auto& vars = (*chosen)["cacheVariables"];
            if (vars.contains("CMAKE_CXX_COMPILER") && vars["CMAKE_CXX_COMPILER"].is_string()) {
                info.detectedCompiler = vars["CMAKE_CXX_COMPILER"].get<std::string>();
                info.source = "CMakePresets.json";
            }
        }
    } catch (const nlohmann::json::exception&) {
    }
}

ToolchainInfo CMakeToolchainDetector::detect(
    const std::filesystem::path& workspaceRoot,
    const project::ProjectMetadata&,
    const project::WorkspaceConfig& config) const {
    ToolchainInfo info;
    info.buildSystem = project::BuildSystem::CMake;
    info.buildToolExecutable = platform::findExecutableInPath("cmake");
    if (info.buildToolExecutable.empty()) {
        info.buildToolExecutable = "cmake";
    }

#ifdef _WIN32
    const char* compilerCandidates[] = {"cl", "clang++", "g++"};
#else
    const char* compilerCandidates[] = {"g++", "clang++", "c++"};
#endif
    for (const char* comp : compilerCandidates) {
        const std::string found = platform::findExecutableInPath(comp);
        if (!found.empty()) {
            appendUnique(info.availableCompilers, found);
        }
    }
    if (!platform::findExecutableInPath("ninja").empty()) {
        appendUnique(info.availableGenerators, "Ninja");
    }
#ifdef _WIN32
    if (!platform::findExecutableInPath("mingw32-make").empty()) {
        appendUnique(info.availableGenerators, "MinGW Makefiles");
    }
#else
    if (!platform::findExecutableInPath("make").empty()) {
        appendUnique(info.availableGenerators, "Unix Makefiles");
    }
#endif

    for (const char* presetsFile : {"CMakeUserPresets.json", "CMakePresets.json"}) {
        const auto presetsPath = workspaceRoot / presetsFile;
        if (const auto raw = fileSystem_.readText(presetsPath); raw.has_value()) {
            parsePresetsToolchain(*raw, config.cmakePreset, info);
        }
    }

    const std::string buildDir = config.buildDirectory.empty() ? "build" : config.buildDirectory;
    if (const auto cache = fileSystem_.readText(workspaceRoot / buildDir / "CMakeCache.txt"); cache.has_value()) {
        parseCMakeCache(*cache, info);
    }

    if (info.detectedCompiler.empty()) {
        if (const char* cxx = std::getenv("CXX"); cxx != nullptr && cxx[0] != '\0') {
            info.detectedCompiler = cxx;
            info.source = "env:CXX";
        } else if (!info.availableCompilers.empty()) {
            info.detectedCompiler = info.availableCompilers.front();
            info.source = "PATH";
        }
    }

    if (info.detectedGenerator.empty() && !info.availableGenerators.empty()) {
        info.detectedGenerator = info.availableGenerators.front();
    }

    if (!config.compiler.empty() && config.compiler != "auto") {
        info.detectedCompiler = config.compiler;
        info.source = "workspace.json";
    }
    if (!config.generator.empty() && config.generator != "auto") {
        info.detectedGenerator = config.generator;
    }

    appendUnique(info.availableCompilers, info.detectedCompiler);
    appendUnique(info.availableGenerators, info.detectedGenerator);
    return info;
}

GradleToolchainDetector::GradleToolchainDetector(const filesystem::IFileSystem& fileSystem)
    : fileSystem_(fileSystem) {}

bool GradleToolchainDetector::supports(const project::ProjectMetadata& metadata) const {
    return metadata.buildSystem == project::BuildSystem::Gradle ||
           metadata.buildSystem == project::BuildSystem::Mixed;
}

ToolchainInfo GradleToolchainDetector::detect(
    const std::filesystem::path& workspaceRoot,
    const project::ProjectMetadata& metadata,
    const project::WorkspaceConfig& config) const {
    ToolchainInfo info;
    info.buildSystem = project::BuildSystem::Gradle;

    const auto wrapper = workspaceRoot / platform::gradleWrapperName();
    if (fileSystem_.isRegularFile(wrapper)) {
        info.buildToolExecutable = wrapper.string();
        info.source = "gradlew";
    } else {
        const std::string sysGradle = platform::findExecutableInPath("gradle");
        info.buildToolExecutable = sysGradle.empty() ? "gradle" : sysGradle;
        info.source = "PATH";
    }

    info.availableJdks = discoverHostJdks();

    std::string requestedMajor;
    if (metadata.languageStandard.rfind("JVM ", 0) == 0) {
        requestedMajor = metadata.languageStandard.substr(4);
    }

    if (!config.jdkPath.empty() && config.jdkPath != "auto") {
        info.detectedJdk = config.jdkPath;
        info.source = "workspace.json";
    } else if (!requestedMajor.empty()) {
        for (const auto& jdk : info.availableJdks) {
            if (jdk.find(requestedMajor) != std::string::npos) {
                info.detectedJdk = jdk;
                info.source = "gradle-toolchain";
                break;
            }
        }
    }

    if (info.detectedJdk.empty() && !info.availableJdks.empty()) {
        info.detectedJdk = info.availableJdks.front();
    }
    appendUnique(info.availableJdks, info.detectedJdk);
    return info;
}

void ToolchainDetectorRegistry::registerDetector(std::unique_ptr<IToolchainDetector> detector) {
    if (detector) {
        detectors_.push_back(std::move(detector));
    }
}

ToolchainInfo ToolchainDetectorRegistry::detect(
    const std::filesystem::path& workspaceRoot,
    const project::ProjectMetadata& metadata,
    const project::WorkspaceConfig& config) const {
    for (const auto& detector : detectors_) {
        if (detector->supports(metadata)) {
            return detector->detect(workspaceRoot, metadata, config);
        }
    }
    return ToolchainInfo{};
}

}
