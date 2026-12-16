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
#include "synapse/ui/app/EditorApplication.hpp"

#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc >= 2 && std::string(argv[1]) == "--cli") {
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
        std::vector<std::string> cliArgs;
        for (int i = 2; i < argc; ++i) {
            cliArgs.emplace_back(argv[i]);
        }
        const auto response = dispatcher.dispatch(cliArgs);
        if (!response.output.empty()) {
            std::cout << response.output;
        }
        if (!response.error.empty()) {
            std::cerr << response.error;
        }
        return response.exitCode;
    }

    std::filesystem::path workspace = std::filesystem::current_path();
    if (argc >= 2) {
        workspace = argv[1];
    }

    synapse::ui::app::EditorApplication app(workspace);
    return app.run();
}
