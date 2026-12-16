#include "synapse/core/project/CMakeProjectAnalyzer.hpp"

#include <algorithm>
#include <cctype>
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
    if (target.name.empty() || target.name.find("${") != std::string::npos) {
        return;
    }
    const auto it = std::find_if(vec.begin(), vec.end(), [&](const BuildTarget& existing) {
        return existing.name == target.name && existing.kind == target.kind;
    });
    if (it == vec.end()) {
        vec.push_back(target);
    }
}

void appendUniqueDependency(std::vector<ProjectDependency>& vec, const ProjectDependency& dep) {
    if (dep.name.empty() || dep.name.find("${") != std::string::npos) {
        return;
    }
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

std::string expandVariables(
    const std::string& raw,
    const std::unordered_map<std::string, std::string>& variables) {
    std::string result = raw;
    for (int pass = 0; pass < 4; ++pass) {
        bool changed = false;
        std::size_t pos = 0;
        while ((pos = result.find("${", pos)) != std::string::npos) {
            const std::size_t close = result.find('}', pos + 2);
            if (close == std::string::npos) {
                break;
            }
            const std::string varName = result.substr(pos + 2, close - pos - 2);
            if (const auto it = variables.find(varName); it != variables.end()) {
                result.replace(pos, close - pos + 1, it->second);
                pos += it->second.size();
                changed = true;
            } else {
                pos = close + 1;
            }
        }
        if (!changed) {
            break;
        }
    }
    return result;
}

std::string stripQuotes(std::string s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        return s.substr(1, s.size() - 2);
    }
    return s;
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

    std::unordered_map<std::string, std::string> variables;
    variables["CMAKE_SOURCE_DIR"] = rootPath.generic_string();
    variables["CMAKE_CURRENT_SOURCE_DIR"] = rootPath.generic_string();

    const auto rootCMake = rootPath / "CMakeLists.txt";
    if (fileSystem_.isRegularFile(rootCMake)) {
        parseCMakeFile(rootPath, rootCMake, metadata, variables);
    }

    const auto cmakeDir = rootPath / "cmake";
    if (fileSystem_.isDirectory(cmakeDir)) {
        for (const auto& file : fileSystem_.listFilesRecursive(cmakeDir, 2)) {
            if (file.extension() == ".cmake") {
                parseCMakeFile(rootPath, file, metadata, variables);
            }
        }
    }

    const auto modulesSnapshot = metadata.modules;
    for (const auto& subdir : modulesSnapshot) {
        const auto subCMake = rootPath / subdir / "CMakeLists.txt";
        if (fileSystem_.isRegularFile(subCMake)) {
            auto subVars = variables;
            parseCMakeFile(rootPath, subCMake, metadata, subVars);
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
    ProjectMetadata& metadata,
    std::unordered_map<std::string, std::string>& variables) const {
    const auto raw = fileSystem_.readText(filePath);
    if (!raw.has_value()) {
        return;
    }

    const std::string relPath = relativeString(rootPath, filePath);
    appendUnique(metadata.buildFiles, relPath);
    const std::string content = stripCMakeComments(*raw);

    static const std::regex setVarRegex(
        R"(set\s*\(\s*([A-Za-z0-9_]+)\s+(?:\"([^\"]*)\"|([^\s\)]+)))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), setVarRegex), end; it != end; ++it) {
        const std::string varName = (*it)[1].str();
        const std::string rawVal = (*it)[2].matched ? (*it)[2].str() : (*it)[3].str();
        if (rawVal != "CACHE" && rawVal != "PARENT_SCOPE" && rawVal != "FORCE") {
            variables[varName] = expandVariables(rawVal, variables);
        }
    }

    std::smatch match;
    static const std::regex projectRegex(
        R"(project\s*\(\s*([A-Za-z0-9_.\-${}]+)(?:\s+VERSION\s+([A-Za-z0-9_.\-${}]+))?)",
        std::regex::icase);
    if (std::regex_search(content, match, projectRegex)) {
        const std::string projName = stripQuotes(expandVariables(match[1].str(), variables));
        if (!projName.empty() && projName.find("${") == std::string::npos) {
            variables["PROJECT_NAME"] = projName;
            if (filePath == rootPath / "CMakeLists.txt") {
                metadata.projectName = projName;
                variables["CMAKE_PROJECT_NAME"] = projName;
            }
        }
        if (match[2].matched) {
            const std::string ver = stripQuotes(expandVariables(match[2].str(), variables));
            if (!ver.empty() && ver.find("${") == std::string::npos) {
                variables["PROJECT_VERSION"] = ver;
                if (filePath == rootPath / "CMakeLists.txt") {
                    metadata.version = ver;
                }
            }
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
        R"(add_executable\s*\(\s*([A-Za-z0-9_.\-${}]+))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), execRegex), end; it != end; ++it) {
        const std::string targetName = stripQuotes(expandVariables((*it)[1].str(), variables));
        appendUniqueTarget(metadata.targets, BuildTarget{targetName, "executable", relPath});
    }

    static const std::regex libRegex(
        R"(add_library\s*\(\s*([A-Za-z0-9_.\-${}]+)(?:\s+(STATIC|SHARED|INTERFACE|OBJECT|MODULE))?)",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), libRegex), end; it != end; ++it) {
        const std::string targetName = stripQuotes(expandVariables((*it)[1].str(), variables));
        std::string kind = "library";
        if ((*it)[2].matched) {
            std::string qualifier = (*it)[2].str();
            std::transform(qualifier.begin(), qualifier.end(), qualifier.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            kind = qualifier + "_library";
        }
        appendUniqueTarget(metadata.targets, BuildTarget{targetName, kind, relPath});
    }

    static const std::regex findPkgRegex(
        R"(find_package\s*\(\s*([A-Za-z0-9_.\-${}]+))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), findPkgRegex), end; it != end; ++it) {
        const std::string pkgName = stripQuotes(expandVariables((*it)[1].str(), variables));
        appendUniqueDependency(metadata.dependencies, ProjectDependency{pkgName, "find_package", ""});
    }

    static const std::regex fetchBlockRegex(
        R"(FetchContent_Declare\s*\(([^)]*)\))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), fetchBlockRegex), end; it != end; ++it) {
        const std::string block = (*it)[1].str();
        std::smatch nameMatch;
        static const std::regex firstTokenRegex(R"(\s*([A-Za-z0-9_.\-${}]+))");
        if (std::regex_search(block, nameMatch, firstTokenRegex)) {
            std::string depVersion;
            std::smatch tagMatch;
            static const std::regex tagRegex(R"(GIT_TAG\s+([A-Za-z0-9_.\-/${}]+))", std::regex::icase);
            if (std::regex_search(block, tagMatch, tagRegex)) {
                depVersion = stripQuotes(expandVariables(tagMatch[1].str(), variables));
            }
            const std::string depName = stripQuotes(expandVariables(nameMatch[1].str(), variables));
            appendUniqueDependency(
                metadata.dependencies,
                ProjectDependency{depName, "FetchContent", depVersion});
        }
    }

    static const std::regex pkgCheckRegex(
        R"(pkg_check_modules\s*\(\s*[A-Za-z0-9_]+\s+(?:REQUIRED\s+)?(?:IMPORTED_TARGET\s+)?([A-Za-z0-9_.\-]+))",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), pkgCheckRegex), end; it != end; ++it) {
        appendUniqueDependency(metadata.dependencies, ProjectDependency{(*it)[1].str(), "pkg-config", ""});
    }

    static const std::regex subdirRegex(
        R"(add_subdirectory\s*\(\s*\"?([A-Za-z0-9_./\-${}]+)\"?)",
        std::regex::icase);
    for (std::sregex_iterator it(content.begin(), content.end(), subdirRegex), end; it != end; ++it) {
        const std::string sub = stripQuotes(expandVariables((*it)[1].str(), variables));
        if (!sub.empty() && sub.find("${") == std::string::npos) {
            appendUnique(metadata.modules, sub);
        }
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
