#include "synapse/cli/CliDispatcher.hpp"
#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/BuiltInAgentTools.hpp"
#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/ipc/MainThreadDispatcher.hpp"
#include "synapse/core/ipc/UnixSocketIpc.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <thread>

namespace {

TEST(IpcBridgeTests, ForwardsCliPatchLiveToServerAndStagesInlineReview) {
    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_ipc_bridge_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir);
    const auto filePath = tempDir / "demo.cpp";

    synapse::core::events::EventBus serverBus;
    synapse::core::filesystem::LocalFileSystem fs;
    ASSERT_TRUE(fs.writeText(filePath, "int val = 1;\n"));

    synapse::core::project::ProjectAnalyzerRegistry analyzers;
    analyzers.registerAnalyzer(std::make_unique<synapse::core::project::CMakeProjectAnalyzer>(fs));

    synapse::core::project::WorkspaceService serverWorkspace(fs, analyzers, &serverBus);
    ASSERT_TRUE(serverWorkspace.openWorkspace(tempDir));
    synapse::core::editor::EditorService serverEditor(fs, &serverBus);
    synapse::core::diff::AgentChangeReviewService serverReview(fs, &serverEditor, &serverBus);
    synapse::core::ax::AgentToolRegistry serverTools(&serverBus);
    synapse::core::ax::registerBuiltInAgentTools(serverTools, fs, serverWorkspace, &serverEditor, &serverReview);

    synapse::core::ipc::MainThreadDispatcher dispatcher;
    synapse::core::ipc::UnixSocketIpcServer server;
    const auto sockPath = synapse::core::ipc::UnixSocketIpcServer::defaultSocketPath(serverWorkspace.rootPath());

    ASSERT_TRUE(server.start(sockPath, [&](const nlohmann::json& req) -> nlohmann::json {
        if (req.value("method", "") == "ping") {
            return {{"ok", true}};
        }
        if (req.value("method", "") == "ax.exec") {
            return dispatcher.invokeSync([&]() {
                return serverTools.execute(req.value("tool", ""), req.value("args", nlohmann::json::object())).toJson();
            });
        }
        return {{"ok", false}, {"error", "unknown"}};
    }));

    std::atomic<bool> pumping{true};
    std::thread mainPump([&]() {
        while (pumping.load()) {
            dispatcher.drain();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    });

    synapse::core::project::WorkspaceService cliWorkspace(fs, analyzers);
    synapse::core::ax::AgentToolRegistry cliTools;
    synapse::core::ax::registerBuiltInAgentTools(cliTools, fs, cliWorkspace);
    synapse::core::ipc::UnixSocketIpcClient client;
    synapse::cli::CliDispatcher cli(cliWorkspace, cliTools, &client);

    const auto resp = cli.dispatch({
        "patch", "demo.cpp", "--old", "int val = 1;", "--new", "int val = 42;",
        "--workspace", tempDir.string(), "--json"});
    ASSERT_EQ(resp.exitCode, 0);
    const auto respJson = nlohmann::json::parse(resp.output);
    EXPECT_TRUE(respJson["ok"].get<bool>());
    EXPECT_TRUE(respJson["data"].value("stagedForReview", false));

    EXPECT_TRUE(serverReview.hasPendingReview(filePath));
    EXPECT_EQ(fs.readText(filePath).value_or(""), "int val = 1;\n");

    pumping.store(false);
    dispatcher.cancelAll();
    mainPump.join();
    server.stop();
    std::filesystem::remove_all(tempDir);
}

}
