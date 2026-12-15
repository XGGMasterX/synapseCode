#include "synapse/core/build/BuildRunners.hpp"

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
    const std::filesystem::path& workspaceRoot,
    const project::ProjectMetadata& metadata,
    const project::WorkspaceConfig& config,
    const ToolchainInfo& toolchain) const {
    CommandPlan p;
    p.workingDir = workspaceRoot;
    const std::string cmakeBin = toolchain.buildToolExecutable.empty() ? "cmake" : toolchain.buildToolExecutable;
    const std::string buildDir = config.buildDirectory.empty() ? "build" : config.buildDirectory;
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
                p.args.push_back(buildDir);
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
            p.valid = true;
            break;
        }
        case BuildAction::Build: {
            p.args = {cmakeBin, "--build", buildDir, "--parallel", std::to_string(jobs)};
            if (!config.activeTarget.empty()) {
                p.args.push_back("--target");
                p.args.push_back(config.activeTarget);
            }
            p.valid = true;
            break;
        }
        case BuildAction::Test: {
            p.args = {"ctest", "--test-dir", buildDir, "--output-on-failure", "-j", std::to_string(jobs)};
            p.valid = true;
            break;
        }
        case BuildAction::Run: {
            std::string targetName = config.activeTarget;
            if (targetName.empty()) {
                for (const auto& t : metadata.targets) {
                    if (t.kind == "executable") {
                        targetName = t.name;
                        break;
                    }
                }
            }
            if (targetName.empty()) {
                p.error = "No executable target selected";
                return p;
            }
            const std::filesystem::path candidates[] = {
                workspaceRoot / buildDir / targetName,
                workspaceRoot / buildDir / "bin" / targetName,
                workspaceRoot / buildDir / config.buildType / targetName,
            };
            std::filesystem::path resolvedExe;
            for (const auto& c : candidates) {
                if (fileSystem_.isRegularFile(c)) {
                    resolvedExe = c;
                    break;
                }
            }
            if (resolvedExe.empty()) {
                p.error = "Executable not found in build directory: " + targetName + " (build first)";
                return p;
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
    const std::filesystem::path& workspaceRoot,
    const project::ProjectMetadata& metadata,
    const project::WorkspaceConfig& config,
    const ToolchainInfo& toolchain) const {
    CommandPlan p;
    p.workingDir = workspaceRoot;

    std::string gradleBin = toolchain.buildToolExecutable;
    if (gradleBin.empty()) {
        const auto wrapper = workspaceRoot / "gradlew";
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
            break;
        case BuildAction::Build:
            p.args.push_back("build");
            p.args.push_back("--max-workers=" + std::to_string(jobs));
            break;
        case BuildAction::Test:
            p.args.push_back("test");
            p.args.push_back("--max-workers=" + std::to_string(jobs));
            break;
        case BuildAction::Run: {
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
