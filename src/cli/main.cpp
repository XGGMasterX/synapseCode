#include "synapse/cli/CliDispatcher.hpp"
#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/BuiltInAgentTools.hpp"
#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/build/BuildRunners.hpp"
#include "synapse/core/build/ToolchainDetectors.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/git/GitCliService.hpp"
#include "synapse/core/github/GhCliGitHubService.hpp"
#include "synapse/core/ipc/LocalIpcFactory.hpp"
#include "synapse/core/process/ProcessRunnerFactory.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/GradleProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

#include <iostream>
#include <memory>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    synapse::core::events::EventBus eventBus;
    synapse::core::filesystem::LocalFileSystem fileSystem;
    auto processRunner = synapse::core::process::createDefaultProcessRunner();
    synapse::core::git::GitCliService gitService(*processRunner, &eventBus);
    synapse::core::github::GhCliGitHubService githubService(*processRunner);

    synapse::core::project::ProjectAnalyzerRegistry analyzerRegistry;
    analyzerRegistry.registerAnalyzer(std::make_unique<synapse::core::project::CMakeProjectAnalyzer>(fileSystem));
    analyzerRegistry.registerAnalyzer(std::make_unique<synapse::core::project::GradleProjectAnalyzer>(fileSystem));

    synapse::core::project::WorkspaceService workspaceService(fileSystem, analyzerRegistry, &eventBus);
    synapse::core::build::ToolchainDetectorRegistry toolchainRegistry;
    toolchainRegistry.registerDetector(std::make_unique<synapse::core::build::CMakeToolchainDetector>(fileSystem));
    toolchainRegistry.registerDetector(std::make_unique<synapse::core::build::GradleToolchainDetector>(fileSystem));
    synapse::core::build::AsyncBuildService buildService(*processRunner, toolchainRegistry, workspaceService, &eventBus);
    buildService.registerRunner(std::make_unique<synapse::core::build::CMakeBuildRunner>(fileSystem));
    buildService.registerRunner(std::make_unique<synapse::core::build::GradleBuildRunner>(fileSystem));

    synapse::core::editor::EditorService editorService(fileSystem, &eventBus);
    synapse::core::ax::AgentToolRegistry toolRegistry(&eventBus);
    synapse::core::ax::registerBuiltInAgentTools(
        toolRegistry,
        fileSystem,
        workspaceService,
        &editorService,
        nullptr,
        &gitService,
        &githubService,
        &buildService);

    auto ipcClient = synapse::core::ipc::createDefaultIpcClient();
    synapse::cli::CliDispatcher dispatcher(workspaceService, toolRegistry, ipcClient.get());

    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(argc > 1 ? argc - 1 : 0));
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    if (args.size() >= 2 && args[0] == "ax" && args[1] == "repl") {
        std::string workspacePath = ".";
        bool offline = false;
        for (std::size_t i = 2; i < args.size(); ++i) {
            if (args[i] == "--workspace" && i + 1 < args.size()) {
                workspacePath = args[++i];
            } else if (args[i] == "--offline") {
                offline = true;
            }
        }
        workspaceService.openWorkspace(workspacePath);
        return dispatcher.runRepl(std::cin, std::cout, offline);
    }

    const auto response = dispatcher.dispatch(args);
    if (!response.output.empty()) {
        std::cout << response.output;
    }
    if (!response.error.empty()) {
        std::cerr << response.error;
    }
    return response.exitCode;
}
