#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/plugins/PluginManager.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <sstream>

namespace {

TEST(PluginSystemTests, LoadsSymmetricIndentPluginAndFormatsEfficiently) {
    const auto localPluginSo =
        std::filesystem::path(SYNAPSE_SOURCE_DIR) /
        ".local" / "plugins" / "symmetric-indent" / "build" / "libsynapse_symmetric_indent.so";
    if (!std::filesystem::is_regular_file(localPluginSo)) {
        GTEST_SKIP() << "Local symmetric-indent plugin not built at " << localPluginSo;
    }

    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_plugin_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir);
    const auto cppFile = tempDir / "sample.cpp";
    const auto cmakeFile = tempDir / "CMakeLists.txt";

    synapse::core::events::EventBus bus;
    synapse::core::filesystem::LocalFileSystem fs;
    ASSERT_TRUE(fs.writeText(
        cppFile,
        "#include <iostream>\n"
        "class Demo {\n"
        "    public:\n"
        "void run(int x) {\n"
        "if (x > 0) {\n"
        "const char* s = \"not a brace { }\";\n"
        "std::cout << s;\n"
        "} else {\n"
        "    switch (x) {\n"
        "case 0:\n"
        "return;\n"
        "default:\n"
        "break;\n"
        "}\n"
        "}\n"
        "}\n"
        "};\n"));

    ASSERT_TRUE(fs.writeText(
        cmakeFile,
        "if(WIN32)\n"
        "message(STATUS \"win\")\n"
        "elseif(UNIX)\n"
        "message(STATUS \"unix\")\n"
        "endif()\n"));

    synapse::core::project::ProjectAnalyzerRegistry analyzers;
    analyzers.registerAnalyzer(std::make_unique<synapse::core::project::CMakeProjectAnalyzer>(fs));
    synapse::core::project::WorkspaceService workspace(fs, analyzers, &bus);
    ASSERT_TRUE(workspace.openWorkspace(tempDir));

    synapse::core::editor::EditorService editor(fs, &bus);
    synapse::core::diff::AgentChangeReviewService review(fs, &editor, &bus);
    synapse::core::ax::AgentToolRegistry tools(&bus);

    synapse::core::plugins::PluginManager plugins(fs, workspace, editor, &review, &tools);
    std::string loadErr;
    ASSERT_TRUE(plugins.loadLibrary(localPluginSo, &loadErr)) << loadErr;
    ASSERT_EQ(plugins.loadedPlugins().size(), 1U);
    EXPECT_TRUE(tools.hasTool("plugin.symmetric_indent.format"));

    ASSERT_TRUE(editor.openFile(cppFile));
    const auto res = tools.execute("plugin.symmetric_indent.format", nlohmann::json::object());
    ASSERT_TRUE(res.ok) << res.error;

    const std::string expectedCpp =
        "#include <iostream>\n"
        "class Demo {\n"
        "public:\n"
        "    void run(int x) {\n"
        "        if (x > 0) {\n"
        "            const char* s = \"not a brace { }\";\n"
        "            std::cout << s;\n"
        "        } else {\n"
        "            switch (x) {\n"
        "            case 0:\n"
        "                return;\n"
        "            default:\n"
        "                break;\n"
        "            }\n"
        "        }\n"
        "    }\n"
        "};\n";
    EXPECT_EQ(editor.activeDocument()->content(), expectedCpp);

    ASSERT_TRUE(editor.openFile(cmakeFile));
    const auto cmakeRes = plugins.executeActiveFormat();
    ASSERT_TRUE(cmakeRes.ok) << cmakeRes.error;
    const std::string expectedCMake =
        "if(WIN32)\n"
        "    message(STATUS \"win\")\n"
        "elseif(UNIX)\n"
        "    message(STATUS \"unix\")\n"
        "endif()\n";
    EXPECT_EQ(editor.activeDocument()->content(), expectedCMake);

    const auto bigFile = tempDir / "large.cpp";
    std::ostringstream big;
    big << "void f() {\n";
    for (int i = 0; i < 10000; ++i) {
        big << "    if (x) {\n";
        big << "int y = " << i << ";\n";
        big << "}\n";
    }
    big << "}\n";
    ASSERT_TRUE(fs.writeText(bigFile, big.str()));
    ASSERT_TRUE(editor.openFile(bigFile));

    const auto t0 = std::chrono::steady_clock::now();
    const auto perfRes = plugins.executeActiveFormat();
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();
    ASSERT_TRUE(perfRes.ok);
    EXPECT_LT(elapsedMs, 100);

    std::filesystem::remove_all(tempDir);
}

TEST(PluginSystemTests, HandlesMissingLibraryGracefully) {
    synapse::core::filesystem::LocalFileSystem fs;
    synapse::core::project::ProjectAnalyzerRegistry analyzers;
    synapse::core::project::WorkspaceService workspace(fs, analyzers);
    synapse::core::editor::EditorService editor(fs);
    synapse::core::plugins::PluginManager plugins(fs, workspace, editor);

    std::string err;
    EXPECT_FALSE(plugins.loadLibrary("/nonexistent/plugin.so", &err));
    EXPECT_FALSE(err.empty());
}

}
