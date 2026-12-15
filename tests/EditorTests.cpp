#include "synapse/core/editor/Document.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/syntax/SyntaxTokenizer.hpp"

#include <filesystem>
#include <gtest/gtest.h>

namespace {

TEST(EditorTests, DetectsLanguagesAndCalculatesPositions) {
    EXPECT_EQ(synapse::core::editor::Document::detectLanguageId("main.cpp"), "cpp");
    EXPECT_EQ(synapse::core::editor::Document::detectLanguageId("App.java"), "java");
    EXPECT_EQ(synapse::core::editor::Document::detectLanguageId("Service.kt"), "kotlin");
    EXPECT_EQ(synapse::core::editor::Document::detectLanguageId("CMakeLists.txt"), "cmake");
    EXPECT_EQ(synapse::core::editor::Document::detectLanguageId("build.gradle.kts"), "gradle");
    EXPECT_EQ(synapse::core::editor::Document::detectLanguageId("workspace.json"), "json");

    synapse::core::editor::Document doc("sample.cpp", "int main() {\n    return 0;\n}\n");
    EXPECT_EQ(doc.lineCount(), 4U);
    EXPECT_EQ(doc.readLineRange(1, 2), "int main() {\n    return 0;");

    const auto pos = doc.positionFromOffset(17);
    EXPECT_EQ(pos.line, 2U);
    EXPECT_EQ(pos.column, 5U);
}

TEST(EditorTests, SupportsUndoRedoAndSaving) {
    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_editor_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir);
    const auto filePath = tempDir / "demo.cpp";

    synapse::core::events::EventBus bus;
    synapse::core::filesystem::LocalFileSystem fs;
    ASSERT_TRUE(fs.writeText(filePath, "int x = 1;\n"));

    synapse::core::editor::EditorService editor(fs, &bus);
    ASSERT_TRUE(editor.openFile(filePath));
    ASSERT_NE(editor.activeDocument(), nullptr);
    EXPECT_FALSE(editor.activeDocument()->isDirty());

    ASSERT_TRUE(editor.applyEdit("int x = 2;\n"));
    EXPECT_TRUE(editor.activeDocument()->isDirty());
    EXPECT_EQ(editor.activeDocument()->content(), "int x = 2;\n");

    ASSERT_TRUE(editor.undo());
    EXPECT_EQ(editor.activeDocument()->content(), "int x = 1;\n");

    ASSERT_TRUE(editor.redo());
    EXPECT_EQ(editor.activeDocument()->content(), "int x = 2;\n");

    ASSERT_TRUE(editor.saveActive());
    EXPECT_FALSE(editor.activeDocument()->isDirty());
    EXPECT_EQ(fs.readText(filePath).value_or(""), "int x = 2;\n");

    std::filesystem::remove_all(tempDir);
}

TEST(EditorTests, TokenizesCppAndKotlinSyntax) {
    synapse::core::syntax::SyntaxTokenizerRegistry registry;

    const auto cppTokens = registry.resolve("cpp").tokenizeLine("return 42; // ok");
    ASSERT_FALSE(cppTokens.empty());
    EXPECT_EQ(cppTokens.front().kind, synapse::core::syntax::TokenKind::Keyword);
    EXPECT_EQ(cppTokens.back().kind, synapse::core::syntax::TokenKind::Comment);

    const auto ktTokens = registry.resolve("kotlin").tokenizeLine("val name: String = \"synapse\"");
    ASSERT_FALSE(ktTokens.empty());
    EXPECT_EQ(ktTokens.front().kind, synapse::core::syntax::TokenKind::Keyword);
}

}
