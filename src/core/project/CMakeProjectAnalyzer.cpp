#include "synapse/core/project/CMakeProjectAnalyzer.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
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

std::string stripCMakeComments(const std::string& content) {
    std::string output;
    output.reserve(content.size());
    std::size_t i = 0;
    while (i < content.size()) {
        if (content[i] == '#') {
            while (i < content.size() && content[i] != '\n') {
                ++i;
            }
        } else {
            output.push_back(content[i++]);
        }
    }
    return output;
}

std::string relativeString(const std::filesystem::path& root, const std::filesystem::path& file) {
    std::error_code ec;
    const auto rel = std::filesystem::relative(file, root, ec);
    return ec ? file.filename().string() : rel.generic_string();
}

}

CMakeProjectAnalyzer::CMakeProjectAnalyzer(const filesystem::IFileSystem& fileSystem)
    : fileSystem_(fileSystem) {}

std::string CMakeProjectAnalyzer::name() const {
    return "CMakeProjectAnalyzer";
}

bool CMakeProjectAnalyzer::canAnalyze(const std::filesystem::path& rootPath) const {
    return fileSystem_.isRegularFile(rootPath / "CMakeLists.txt");
}

ProjectMetadata CMakeProjectAnalyzer::analyze(const std::filesystem::path& rootPath) const {
    ProjectMetadata metadata;
    metadata.rootPath = rootPath;
    metadata.projectName = rootPath.filename().string();
    metadata.ecosystem = ProjectEcosystem::Cpp;
    metadata.buildSystem = BuildSystem::CMake;

    const auto rootCMake = rootPath / "CMakeLists.txt";
    if (fileSystem_.isRegularFile(rootCMake)) {
        parseCMakeFile(rootPath, rootCMake, metadata);
    }

    const auto cmakeDir = rootPath / "cmake";
    if (fileSystem_.isDirectory(cmakeDir)) {
        for (const auto& file : fileSystem_.listFilesRecursive(cmakeDir, 2)) {
            if (file.extension() == ".cmake") {
                parseCMakeFile(rootPath, file, metadata);
            }
        }
    }

    const auto modulesSnapshot = metadata.modules;
    for (const auto& subdir : modulesSnapshot) {
        const auto subCMake = rootPath / subdir / "CMakeLists.txt";
        if (fileSystem_.isRegularFile(subCMake)) {
            parseCMakeFile(rootPath, subCMake, metadata);
        }
    }

    parsePresets(rootPath, metadata);

    for (const char* candidate : {"src", "include", "tests", "lib", "app"}) {
        if (fileSystem_.isDirectory(rootPath / candidate)) {
            appendUnique(metadata.sourceRoots, candidate);
        }
    }

    return metadata;
}

void CMakeProjectAnalyzer::parseCMakeFile(
    const std::filesystem::path& rootPath,
    const std::filesystem::path& filePath,
    ProjectMetadata& metadata) const {
    const auto raw = fileSystem_.readText(filePath);
    if (!raw.has_value()) {
        return;
    }

    const std::string relPath = relativeString(rootPath, filePath);
    appendUnique(metadata.buildFiles, relPath);
    const std::string content = stripCMakeComments(*raw);

    std::smatch match;
    static const std::regex projectRegex(
        R"(project\s*\(\s*([A-Za-z0-9_.\-]+)(?:\s+VERSION\s+([0-9][0-9.\-A-Za-z]*))?)",
        std::regex::icase);
    if (filePath == rootPath / "CMakeLists.txt" && std::regex_search(content, match, projectRegex)) {
        metadata.projectName = match[1].str();
        if (match[2].matched) {
            metadata.version = match[2].str();
        }
    }

    static const std::regex cxxStdRegex(
        R"(set\s*\(\s*CMAKE_CXX_STANDARD\s+([0-9]+))",
        std::regex::icase);
    if (metadata.languageStandard.empty() && std::regex_search(content, match, cxxStdRegex)) {
        metadata.languageStandard = "C++" + match[1].str();
    }

    static const std::regex cxxFeatureRegex(R"(cxx_std_([0-9]+))", std::regex::icase);
    if (metadata.languageStandard.empty() && std::regex_search(content, match, cxxFeatureRegex)) {
        metadata.languageStandard = "C++" + match[1].str();
    }

    static const std::regex execRegex(
        R"(add_executable\s*\(\s*([A-Za-z0-9_.\-]+))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), execRegex), end; it != end; ++it) {
        appendUniqueTarget(metadata.targets, BuildTarget{(*it)[1].str(), "executable", relPath});
    }

    static const std::regex libRegex(
        R"(add_library\s*\(\s*([A-Za-z0-9_.\-]+)(?:\s+(STATIC|SHARED|INTERFACE|OBJECT|MODULE))?)",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), libRegex), end; it != end; ++it) {
        std::string kind = "library";
        if ((*it)[2].matched) {
            std::string qualifier = (*it)[2].str();
            std::transform(qualifier.begin(), qualifier.end(), qualifier.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            kind = qualifier + "_library";
        }
        appendUniqueTarget(metadata.targets, BuildTarget{(*it)[1].str(), kind, relPath});
    }

    static const std::regex findPkgRegex(
        R"(find_package\s*\(\s*([A-Za-z0-9_.\-]+))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), findPkgRegex), end; it != end; ++it) {
        appendUniqueDependency(metadata.dependencies, ProjectDependency{(*it)[1].str(), "find_package", ""});
    }

    static const std::regex fetchBlockRegex(
        R"(FetchContent_Declare\s*\(([^)]*)\))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), fetchBlockRegex), end; it != end; ++it) {
        const std::string block = (*it)[1].str();
        std::smatch nameMatch;
        static const std::regex firstTokenRegex(R"(\s*([A-Za-z0-9_.\-]+))");
        if (std::regex_search(block, nameMatch, firstTokenRegex)) {
            std::string depVersion;
            std::smatch tagMatch;
            static const std::regex tagRegex(R"(GIT_TAG\s+([A-Za-z0-9_.\-/]+))", std::regex::icase);
            if (std::regex_search(block, tagMatch, tagRegex)) {
                depVersion = tagMatch[1].str();
            }
            appendUniqueDependency(
                metadata.dependencies,
                ProjectDependency{nameMatch[1].str(), "FetchContent", depVersion});
        }
    }

    static const std::regex pkgCheckRegex(
        R"(pkg_check_modules\s*\(\s*[A-Za-z0-9_]+\s+(?:REQUIRED\s+)?(?:IMPORTED_TARGET\s+)?([A-Za-z0-9_.\-]+))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), pkgCheckRegex), end; it != end; ++it) {
        appendUniqueDependency(metadata.dependencies, ProjectDependency{(*it)[1].str(), "pkg-config", ""});
    }

    static const std::regex subdirRegex(
        R"(add_subdirectory\s*\(\s*\"?([A-Za-z0-9_./\-]+)\"?)",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), subdirRegex), end; it != end; ++it) {
        appendUnique(metadata.modules, (*it)[1].str());
    }
}

void CMakeProjectAnalyzer::parsePresets(
    const std::filesystem::path& rootPath,
    ProjectMetadata& metadata) const {
    const auto presetsPath = rootPath / "CMakePresets.json";
    if (!fileSystem_.isRegularFile(presetsPath)) {
        return;
    }
    const auto raw = fileSystem_.readText(presetsPath);
    if (!raw.has_value()) {
        return;
    }
    appendUnique(metadata.buildFiles, "CMakePresets.json");
    try {
        const auto parsed = nlohmann::json::parse(*raw);
        if (parsed.contains("configurePresets") && parsed["configurePresets"].is_array()) {
            for (const auto& preset : parsed["configurePresets"]) {
                if (preset.contains("name") && preset["name"].is_string()) {
                    appendUnique(metadata.presets, preset["name"].get<std::string>());
                }
            }
        }
    } catch (const nlohmann::json::exception&) {
    }
}

}
