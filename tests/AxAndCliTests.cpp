#include "synapse/cli/CliDispatcher.hpp"
#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/BuiltInAgentTools.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/GradleProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

#include <filesystem>
#include <gtest/gtest.h>
#include <sstream>

namespace {

TEST(AxAndCliTests, ExecutesProjectConfigAndCodeToolsThroughCliAndRepl) {
    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_ax_cli_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir / "src");

    synapse::core::events::EventBus bus;
    synapse::core::filesystem::LocalFileSystem fs;
    ASSERT_TRUE(fs.writeText(
        tempDir / "CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.24)\n"
        "project(sampleApp VERSION 0.1.0 LANGUAGES CXX)\n"
        "set(CMAKE_CXX_STANDARD 20)\n"
        "add_executable(sampleApp src/main.cpp)\n"));
    ASSERT_TRUE(fs.writeText(
        tempDir / "src" / "main.cpp",
        "int main() { return 1; }\n"));

    synapse::core::project::ProjectAnalyzerRegistry analyzers;
    analyzers.registerAnalyzer(std::make_unique<synapse::core::project::CMakeProjectAnalyzer>(fs));
    analyzers.registerAnalyzer(std::make_unique<synapse::core::project::GradleProjectAnalyzer>(fs));

    synapse::core::project::WorkspaceService workspace(fs, analyzers, &bus);
    synapse::core::editor::EditorService editor(fs, &bus);
    synapse::core::ax::AgentToolRegistry tools(&bus);
    synapse::core::ax::registerBuiltInAgentTools(tools, fs, workspace, &editor);

    synapse::cli::CliDispatcher cli(workspace, tools);

    const auto inspectRes = cli.dispatch({"inspect", tempDir.string(), "--json"});
    ASSERT_EQ(inspectRes.exitCode, 0);
    const auto inspectJson = nlohmann::json::parse(inspectRes.output);
    EXPECT_TRUE(inspectJson["ok"].get<bool>());
    EXPECT_EQ(inspectJson["data"]["project"]["projectName"].get<std::string>(), "sampleApp");

    const auto cfgSet = cli.dispatch({
        "config", "set", "buildType", "Release", "--workspace", tempDir.string(), "--json"});
    ASSERT_EQ(cfgSet.exitCode, 0);
    const auto cfgGet = cli.dispatch({
        "config", "get", "buildType", "--workspace", tempDir.string(), "--json"});
    ASSERT_EQ(cfgGet.exitCode, 0);
    const auto cfgJson = nlohmann::json::parse(cfgGet.output);
    EXPECT_EQ(cfgJson["data"]["value"].get<std::string>(), "Release");

    const auto patchRes = cli.dispatch({
        "patch", "src/main.cpp", "--old", "return 1;", "--new", "return 0;",
        "--workspace", tempDir.string(), "--json"});
    ASSERT_EQ(patchRes.exitCode, 0);
    EXPECT_EQ(fs.readText(tempDir / "src" / "main.cpp").value_or(""), "int main() { return 0; }\n");

    std::istringstream replIn(
        "{\"tool\":\"code.search\",\"args\":{\"query\":\"return 0\"}}\n"
        "{\"tool\":\"ax.manifest\",\"args\":{}}\n"
        "quit\n");
    std::ostringstream replOut;
    ASSERT_EQ(cli.runRepl(replIn, replOut), 0);

    std::istringstream lines(replOut.str());
    std::string line1;
    std::string line2;
    ASSERT_TRUE(std::getline(lines, line1));
    ASSERT_TRUE(std::getline(lines, line2));

    const auto searchResp = nlohmann::json::parse(line1);
    EXPECT_TRUE(searchResp["ok"].get<bool>());
    EXPECT_EQ(searchResp["data"]["count"].get<int>(), 1);

    const auto manifestResp = nlohmann::json::parse(line2);
    EXPECT_TRUE(manifestResp["ok"].get<bool>());
    EXPECT_GE(manifestResp["data"]["tools"].size(), 8U);

    std::filesystem::remove_all(tempDir);
}

}
