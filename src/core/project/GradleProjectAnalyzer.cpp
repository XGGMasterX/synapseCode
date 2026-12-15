#include "synapse/core/project/GradleProjectAnalyzer.hpp"

#include <algorithm>
#include <regex>

namespace synapse::core::project {

namespace {

void appendUnique(std::vector<std::string>& vec, const std::string& value) {
    if (!value.empty() && std::find(vec.begin(), vec.end(), value) == vec.end()) {
        vec.push_back(value);
    }
}

void appendUniqueTarget(std::vector<BuildTarget>& vec, const BuildTarget& target) {
    const auto it = std::find_if(vec.begin(), vec.end(), [&](const BuildTarget& existing) {
        return existing.name == target.name && existing.kind == target.kind;
    });
    if (it == vec.end()) {
        vec.push_back(target);
    }
}

void appendUniqueDependency(std::vector<ProjectDependency>& vec, const ProjectDependency& dep) {
    const auto it = std::find_if(vec.begin(), vec.end(), [&](const ProjectDependency& existing) {
        return existing.name == dep.name && existing.scope == dep.scope;
    });
    if (it == vec.end()) {
        vec.push_back(dep);
    }
}

std::string relativeString(const std::filesystem::path& root, const std::filesystem::path& file) {
    std::error_code ec;
    const auto rel = std::filesystem::relative(file, root, ec);
    return ec ? file.filename().string() : rel.generic_string();
}

std::filesystem::path moduleToRelativePath(std::string moduleName) {
    if (!moduleName.empty() && moduleName.front() == ':') {
        moduleName.erase(moduleName.begin());
    }
    std::replace(moduleName.begin(), moduleName.end(), ':', '/');
    return std::filesystem::path(moduleName);
}

void splitCoordinate(const std::string& coord, std::string& outName, std::string& outVersion) {
    const std::size_t first = coord.find(':');
    if (first == std::string::npos) {
        outName = coord;
        outVersion.clear();
        return;
    }
    const std::size_t second = coord.find(':', first + 1);
    if (second == std::string::npos) {
        outName = coord;
        outVersion.clear();
        return;
    }
    outName = coord.substr(0, second);
    outVersion = coord.substr(second + 1);
}

}

GradleProjectAnalyzer::GradleProjectAnalyzer(const filesystem::IFileSystem& fileSystem)
    : fileSystem_(fileSystem) {}

std::string GradleProjectAnalyzer::name() const {
    return "GradleProjectAnalyzer";
}

bool GradleProjectAnalyzer::canAnalyze(const std::filesystem::path& rootPath) const {
    return fileSystem_.isRegularFile(rootPath / "build.gradle") ||
           fileSystem_.isRegularFile(rootPath / "build.gradle.kts") ||
           fileSystem_.isRegularFile(rootPath / "settings.gradle") ||
           fileSystem_.isRegularFile(rootPath / "settings.gradle.kts");
}

ProjectMetadata GradleProjectAnalyzer::analyze(const std::filesystem::path& rootPath) const {
    ProjectMetadata metadata;
    metadata.rootPath = rootPath;
    metadata.projectName = rootPath.filename().string();
    metadata.buildSystem = BuildSystem::Gradle;
    metadata.ecosystem = ProjectEcosystem::Java;

    bool hasJava = false;
    bool hasKotlin = false;

    for (const char* settingsName : {"settings.gradle.kts", "settings.gradle"}) {
        const auto settingsPath = rootPath / settingsName;
        if (fileSystem_.isRegularFile(settingsPath)) {
            appendUnique(metadata.buildFiles, settingsName);
            parseSettingsFile(settingsPath, metadata);
        }
    }

    for (const char* buildName : {"build.gradle.kts", "build.gradle"}) {
        const auto buildPath = rootPath / buildName;
        if (fileSystem_.isRegularFile(buildPath)) {
            parseBuildFile(rootPath, buildPath, metadata, hasJava, hasKotlin);
        }
    }

    const auto modulesCopy = metadata.modules;
    for (const auto& moduleName : modulesCopy) {
        const auto modDir = rootPath / moduleToRelativePath(moduleName);
        for (const char* buildName : {"build.gradle.kts", "build.gradle"}) {
            const auto modBuild = modDir / buildName;
            if (fileSystem_.isRegularFile(modBuild)) {
                parseBuildFile(rootPath, modBuild, metadata, hasJava, hasKotlin);
            }
        }
        for (const char* srcCandidate : {
                 "src/main/java", "src/main/kotlin", "src/test/java", "src/test/kotlin"}) {
            const auto candidatePath = modDir / srcCandidate;
            if (fileSystem_.isDirectory(candidatePath)) {
                appendUnique(metadata.sourceRoots, relativeString(rootPath, candidatePath));
                if (std::string(srcCandidate).find("kotlin") != std::string::npos) {
                    hasKotlin = true;
                }
                if (std::string(srcCandidate).find("java") != std::string::npos) {
                    hasJava = true;
                }
            }
        }
    }

    for (const char* srcCandidate : {
             "src/main/java", "src/main/kotlin", "src/test/java", "src/test/kotlin"}) {
        if (fileSystem_.isDirectory(rootPath / srcCandidate)) {
            appendUnique(metadata.sourceRoots, srcCandidate);
            if (std::string(srcCandidate).find("kotlin") != std::string::npos) {
                hasKotlin = true;
            }
            if (std::string(srcCandidate).find("java") != std::string::npos) {
                hasJava = true;
            }
        }
    }

    if (hasJava && hasKotlin) {
        metadata.ecosystem = ProjectEcosystem::Mixed;
    } else if (hasKotlin) {
        metadata.ecosystem = ProjectEcosystem::Kotlin;
    } else {
        metadata.ecosystem = ProjectEcosystem::Java;
    }

    if (metadata.targets.empty()) {
        appendUniqueTarget(metadata.targets, BuildTarget{"build", "gradle_task", "root"});
        appendUniqueTarget(metadata.targets, BuildTarget{"test", "gradle_task", "root"});
    }

    return metadata;
}

void GradleProjectAnalyzer::parseSettingsFile(
    const std::filesystem::path& filePath,
    ProjectMetadata& metadata) const {
    const auto raw = fileSystem_.readText(filePath);
    if (!raw.has_value()) {
        return;
    }

    const std::string& content = *raw;
    std::smatch match;
    static const std::regex rootNameRegex(R"(rootProject\.name\s*=\s*["']([^"']+)["'])");
    if (std::regex_search(content, match, rootNameRegex)) {
        metadata.projectName = match[1].str();
    }

    static const std::regex includeCallRegex(R"(include\s*\(([^)]+)\)|include\s+([^\n]+))");
    static const std::regex quotedRegex(R"(["']([^"']+)["'])");
    for (std::sregex_iterator it(content.begin(), content.end(), includeCallRegex), end; it != end; ++it) {
        const std::string args = (*it)[1].matched ? (*it)[1].str() : (*it)[2].str();
        for (std::sregex_iterator q(args.begin(), args.end(), quotedRegex), qEnd; q != qEnd; ++q) {
            const std::string mod = (*q)[1].str();
            appendUnique(metadata.modules, mod);
            appendUniqueTarget(metadata.targets, BuildTarget{mod, "gradle_module", filePath.filename().string()});
        }
    }
}

void GradleProjectAnalyzer::parseBuildFile(
    const std::filesystem::path& rootPath,
    const std::filesystem::path& filePath,
    ProjectMetadata& metadata,
    bool& hasJava,
    bool& hasKotlin) const {
    const auto raw = fileSystem_.readText(filePath);
    if (!raw.has_value()) {
        return;
    }

    const std::string relPath = relativeString(rootPath, filePath);
    appendUnique(metadata.buildFiles, relPath);
    const std::string& content = *raw;

    if (content.find("kotlin") != std::string::npos || filePath.extension() == ".kts") {
        if (content.find("org.jetbrains.kotlin") != std::string::npos ||
            content.find("kotlin(\"") != std::string::npos ||
            content.find("kotlin('") != std::string::npos) {
            hasKotlin = true;
        }
    }
    if (content.find("id(\"java\")") != std::string::npos ||
        content.find("id 'java'") != std::string::npos ||
        content.find("java-library") != std::string::npos ||
        content.find("application") != std::string::npos) {
        hasJava = true;
    }

    std::smatch match;
    static const std::regex versionRegex(R"(version\s*=\s*["']([^"']+)["']|version\s+["']([^"']+)["'])");
    if (metadata.version.empty() && std::regex_search(content, match, versionRegex)) {
        metadata.version = match[1].matched ? match[1].str() : match[2].str();
    }

    static const std::regex jvmToolchainRegex(
        R"((?:JavaLanguageVersion\.of|jvmToolchain)\s*\(\s*([0-9]+)\s*\))");
    if (metadata.languageStandard.empty() && std::regex_search(content, match, jvmToolchainRegex)) {
        metadata.languageStandard = "JVM " + match[1].str();
    }

    static const std::regex sourceCompatRegex(
        R"((?:sourceCompatibility|jvmTarget)\s*=?\s*["']?(?:JavaVersion\.VERSION_)?([0-9_]+)["']?)");
    if (metadata.languageStandard.empty() && std::regex_search(content, match, sourceCompatRegex)) {
        std::string ver = match[1].str();
        std::replace(ver.begin(), ver.end(), '_', '.');
        metadata.languageStandard = "JVM " + ver;
    }

    static const std::regex depRegex(
        R"((implementation|api|compileOnly|runtimeOnly|testImplementation|kapt|ksp)\s*\(?\s*["']([^"']+)["']\s*\)?)");
    for (std::sregex_iterator it(content.begin(), content.end(), depRegex), end; it != end; ++it) {
        std::string depName;
        std::string depVersion;
        splitCoordinate((*it)[2].str(), depName, depVersion);
        appendUniqueDependency(metadata.dependencies, ProjectDependency{depName, (*it)[1].str(), depVersion});
    }

    if (content.find("application") != std::string::npos) {
        appendUniqueTarget(metadata.targets, BuildTarget{"run", "gradle_application", relPath});
    }
    if (content.find("org.springframework.boot") != std::string::npos) {
        appendUniqueTarget(metadata.targets, BuildTarget{"bootRun", "spring_boot", relPath});
    }
    if (content.find("com.android.application") != std::string::npos) {
        appendUniqueTarget(metadata.targets, BuildTarget{"assembleDebug", "android_app", relPath});
    }
}

}
