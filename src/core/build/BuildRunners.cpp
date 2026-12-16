#include "synapse/core/build/BuildRunners.hpp"
#include "synapse/core/platform/PlatformUtils.hpp"

#include <algorithm>
#include <sstream>

namespace synapse::core::build {

namespace {

std::vector<std::string> splitCommandArgs(const std::string& raw) {
    std::vector<std::string> out;
    std::string current;
    bool inQuotes = false;
    char quoteChar = '\0';
    for (char ch : raw) {
        if (inQuotes) {
            if (ch == quoteChar) {
                inQuotes = false;
            } else {
                current.push_back(ch);
            }
        } else if (ch == '"' || ch == '\'') {
            inQuotes = true;
            quoteChar = ch;
        } else if (ch == ' ' || ch == '\t') {
            if (!current.empty()) {
                out.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        out.push_back(current);
    }
    return out;
}

std::string joinDisplay(const std::vector<std::string>& args) {
    std::ostringstream ss;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i > 0) {
            ss << ' ';
        }
        ss << args[i];
    }
    return ss.str();
}

std::filesystem::path resolvePathRelative(
    const std::filesystem::path& baseDir,
    const std::string& rawPath) {
    std::filesystem::path p(rawPath);
    return p.is_absolute() ? p : (baseDir / p);
}

std::filesystem::path findExecutableRecursive(
    const std::filesystem::path& dir,
    const std::string& targetName,
    int depth) {
    if (depth > 3) {
        return {};
    }
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        return {};
    }
    for (auto it = std::filesystem::directory_iterator(
             dir, std::filesystem::directory_options::skip_permission_denied, ec);
         !ec && it != std::filesystem::directory_iterator();
         it.increment(ec)) {
        const auto name = it->path().filename().string();
        if (name == "CMakeFiles" || name == "_deps" || name == ".git") {
            continue;
        }
        std::error_code stEc;
        const std::string suffixedName = targetName + platform::executableSuffix();
        if (it->is_regular_file(stEc) &&
            (name == targetName || name == suffixedName) &&
            platform::isExecutableFile(it->path())) {
            return it->path();
        }
        if (it->is_directory(stEc)) {
            const auto found = findExecutableRecursive(it->path(), targetName, depth + 1);
            if (!found.empty()) {
                return found;
            }
        }
    }
    return {};
}

}

std::string toString(BuildAction action) {
    switch (action) {
        case BuildAction::Configure:
            return "configure";
        case BuildAction::Build:
            return "build";
        case BuildAction::Run:
            return "run";
        case BuildAction::Test:
            return "test";
        default:
            return "unknown";
    }
}

CMakeBuildRunner::CMakeBuildRunner(const filesystem::IFileSystem& fileSystem)
    : fileSystem_(fileSystem) {}

bool CMakeBuildRunner::supports(project::BuildSystem buildSystem) const {
    return buildSystem == project::BuildSystem::CMake ||
           buildSystem == project::BuildSystem::Mixed;
}

CommandPlan CMakeBuildRunner::plan(
    BuildAction action,
    const std::filesystem::path& projectRoot,
    const project::ProjectMetadata& metadata,
    const project::WorkspaceConfig& config,
    const ToolchainInfo& toolchain) const {
    CommandPlan p;
    p.workingDir = projectRoot;
    const std::string cmakeBin = toolchain.buildToolExecutable.empty() ? "cmake" : toolchain.buildToolExecutable;
    const std::string buildDirStr = config.buildDirectory.empty() ? "build" : config.buildDirectory;
    const std::filesystem::path buildDirPath = resolvePathRelative(projectRoot, buildDirStr);
    const int jobs = std::clamp(config.maxParallelJobs, 1, 32);

    switch (action) {
        case BuildAction::Configure: {
            p.args = {cmakeBin};
            if (!config.cmakePreset.empty()) {
                p.args.push_back("--preset");
                p.args.push_back(config.cmakePreset);
            } else {
                p.args.push_back("-S");
                p.args.push_back(".");
                p.args.push_back("-B");
                p.args.push_back(buildDirStr);
                if (!toolchain.detectedGenerator.empty()) {
                    p.args.push_back("-G");
                    p.args.push_back(toolchain.detectedGenerator);
                }
                if (!config.buildType.empty()) {
                    p.args.push_back("-DCMAKE_BUILD_TYPE=" + config.buildType);
                }
                if (!toolchain.detectedCompiler.empty()) {
                    p.args.push_back("-DCMAKE_CXX_COMPILER=" + toolchain.detectedCompiler);
                }
            }
            for (const auto& extra : splitCommandArgs(config.configureArgs)) {
                p.args.push_back(extra);
            }
            p.valid = true;
            break;
        }
        case BuildAction::Build: {
            p.args = {cmakeBin, "--build", buildDirStr, "--parallel", std::to_string(jobs)};
            if (!config.activeTarget.empty()) {
                p.args.push_back("--target");
                p.args.push_back(config.activeTarget);
            }
            p.valid = true;
            break;
        }
        case BuildAction::Test: {
            p.args = {"ctest", "--test-dir", buildDirStr, "--output-on-failure", "-j", std::to_string(jobs)};
            p.valid = true;
            break;
        }
        case BuildAction::Run: {
            std::filesystem::path resolvedExe;
            if (!config.executablePath.empty()) {
                const auto explicitPath = resolvePathRelative(projectRoot, config.executablePath);
                if (fileSystem_.isRegularFile(explicitPath)) {
                    resolvedExe = explicitPath;
                } else {
                    p.error = "Configured executablePath not found: " + explicitPath.string();
                    return p;
                }
            } else {
                std::string exeName = config.executableName;
                if (exeName.empty()) {
                    exeName = config.activeTarget;
                }
                if (exeName.empty()) {
                    for (const auto& t : metadata.targets) {
                        if (t.kind == "executable") {
                            exeName = t.name;
                            break;
                        }
                    }
                }
                if (exeName.empty()) {
                    p.error = "No executable target or executableName configured";
                    return p;
                }
                const std::string exeSuffixed = exeName + platform::executableSuffix();
                const std::filesystem::path candidates[] = {
                    buildDirPath / exeSuffixed,
                    buildDirPath / exeName,
                    buildDirPath / "bin" / exeSuffixed,
                    buildDirPath / "bin" / exeName,
                    buildDirPath / config.buildType / exeSuffixed,
                    buildDirPath / config.buildType / exeName,
                    buildDirPath / "bin" / config.buildType / exeSuffixed,
                    buildDirPath / "bin" / config.buildType / exeName,
                };
                for (const auto& c : candidates) {
                    if (fileSystem_.isRegularFile(c)) {
                        resolvedExe = c;
                        break;
                    }
                }
                if (resolvedExe.empty()) {
                    resolvedExe = findExecutableRecursive(buildDirPath, exeName, 0);
                }
                if (resolvedExe.empty()) {
                    p.error = "Executable not found in " + buildDirPath.string() + ": " + exeName +
                              " (build first or set executablePath)";
                    return p;
                }
            }

            if (!config.runWorkingDir.empty()) {
                p.workingDir = resolvePathRelative(projectRoot, config.runWorkingDir);
            }
            p.args = {resolvedExe.string()};
            for (const auto& extra : splitCommandArgs(config.runArgs)) {
                p.args.push_back(extra);
            }
            p.valid = true;
            break;
        }
    }

    p.displayCommand = joinDisplay(p.args);
    return p;
}

GradleBuildRunner::GradleBuildRunner(const filesystem::IFileSystem& fileSystem)
    : fileSystem_(fileSystem) {}

bool GradleBuildRunner::supports(project::BuildSystem buildSystem) const {
    return buildSystem == project::BuildSystem::Gradle ||
           buildSystem == project::BuildSystem::Mixed;
}

CommandPlan GradleBuildRunner::plan(
    BuildAction action,
    const std::filesystem::path& projectRoot,
    const project::ProjectMetadata& metadata,
    const project::WorkspaceConfig& config,
    const ToolchainInfo& toolchain) const {
    CommandPlan p;
    p.workingDir = projectRoot;

    std::string gradleBin = toolchain.buildToolExecutable;
    if (gradleBin.empty()) {
        const auto wrapper = projectRoot / platform::gradleWrapperName();
        gradleBin = fileSystem_.isRegularFile(wrapper) ? wrapper.string() : "gradle";
    }

    const int jobs = std::clamp(config.maxParallelJobs, 1, 32);
    if (!toolchain.detectedJdk.empty()) {
        p.envOverrides["JAVA_HOME"] = toolchain.detectedJdk;
    }

    p.args = {gradleBin};
    switch (action) {
        case BuildAction::Configure:
            p.args.push_back("tasks");
            for (const auto& extra : splitCommandArgs(config.configureArgs)) {
                p.args.push_back(extra);
            }
            break;
        case BuildAction::Build:
            p.args.push_back("build");
            p.args.push_back("--max-workers=" + std::to_string(jobs));
            for (const auto& extra : splitCommandArgs(config.configureArgs)) {
                p.args.push_back(extra);
            }
            break;
        case BuildAction::Test:
            p.args.push_back("test");
            p.args.push_back("--max-workers=" + std::to_string(jobs));
            break;
        case BuildAction::Run: {
            if (!config.runWorkingDir.empty()) {
                p.workingDir = resolvePathRelative(projectRoot, config.runWorkingDir);
            }
            std::string task = "run";
            for (const auto& t : metadata.targets) {
                if (t.kind == "spring_boot") {
                    task = "bootRun";
                    break;
                }
            }
            if (!config.activeTarget.empty() && config.activeTarget.front() == ':') {
                task = config.activeTarget + ":" + task;
            }
            p.args.push_back(task);
            if (!config.runArgs.empty()) {
                p.args.push_back("--args=" + config.runArgs);
            }
            break;
        }
    }

    p.valid = true;
    p.displayCommand = joinDisplay(p.args);
    return p;
}

}
