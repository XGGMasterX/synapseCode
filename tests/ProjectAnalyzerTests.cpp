#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/GradleProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"

#include <algorithm>
#include <filesystem>
#include <gtest/gtest.h>

namespace {

TEST(ProjectAnalyzerTests, AnalyzesCMakeProjectAndPresets) {
    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_cmake_proj_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir / "src");
    std::filesystem::create_directories(tempDir / "include");

    synapse::core::filesystem::LocalFileSystem fs;
    ASSERT_TRUE(fs.writeText(
        tempDir / "CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.24)\n"
        "project(demoEngine VERSION 1.2.0 LANGUAGES CXX)\n"
        "set(CMAKE_CXX_STANDARD 20)\n"
        "find_package(OpenGL REQUIRED)\n"
        "add_library(engine_core STATIC src/core.cpp)\n"
        "add_executable(engine_app src/main.cpp)\n"));
    ASSERT_TRUE(fs.writeText(
        tempDir / "CMakePresets.json",
        R"({"version":3,"configurePresets":[{"name":"linux-debug"},{"name":"linux-release"}]})"));

    synapse::core::project::CMakeProjectAnalyzer analyzer(fs);
    ASSERT_TRUE(analyzer.canAnalyze(tempDir));
    const auto meta = analyzer.analyze(tempDir);

    EXPECT_EQ(meta.projectName, "demoEngine");
    EXPECT_EQ(meta.version, "1.2.0");
    EXPECT_EQ(meta.ecosystem, synapse::core::project::ProjectEcosystem::Cpp);
    EXPECT_EQ(meta.buildSystem, synapse::core::project::BuildSystem::CMake);
    EXPECT_EQ(meta.languageStandard, "C++20");
    EXPECT_EQ(meta.targets.size(), 2U);
    EXPECT_EQ(meta.dependencies.size(), 1U);
    EXPECT_EQ(meta.presets.size(), 2U);

    std::filesystem::remove_all(tempDir);
}

TEST(ProjectAnalyzerTests, AnalyzesGradleKotlinMultiModuleProject) {
    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_gradle_proj_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir / "app" / "src" / "main" / "kotlin");

    synapse::core::filesystem::LocalFileSystem fs;
    ASSERT_TRUE(fs.writeText(
        tempDir / "settings.gradle.kts",
        "rootProject.name = \"synapse-jvm\"\n"
        "include(\":app\", \":core\")\n"));
    ASSERT_TRUE(fs.writeText(
        tempDir / "app" / "build.gradle.kts",
        "plugins {\n"
        "    kotlin(\"jvm\") version \"2.0.20\"\n"
        "    application\n"
        "}\n"
        "version = \"0.5.0\"\n"
        "kotlin {\n"
        "    jvmToolchain(21)\n"
        "}\n"
        "dependencies {\n"
        "    implementation(\"org.jetbrains.kotlinx:kotlinx-coroutines-core:1.9.0\")\n"
        "    testImplementation(\"org.junit.jupiter:junit-jupiter:5.11.0\")\n"
        "}\n"));

    synapse::core::project::GradleProjectAnalyzer analyzer(fs);
    ASSERT_TRUE(analyzer.canAnalyze(tempDir));
    const auto meta = analyzer.analyze(tempDir);

    EXPECT_EQ(meta.projectName, "synapse-jvm");
    EXPECT_EQ(meta.version, "0.5.0");
    EXPECT_EQ(meta.buildSystem, synapse::core::project::BuildSystem::Gradle);
    EXPECT_EQ(meta.languageStandard, "JVM 21");
    EXPECT_EQ(meta.modules.size(), 2U);
    EXPECT_GE(meta.dependencies.size(), 2U);

    const auto hasCoroutines = std::any_of(
        meta.dependencies.begin(),
        meta.dependencies.end(),
        [](const synapse::core::project::ProjectDependency& dep) {
            return dep.name == "org.jetbrains.kotlinx:kotlinx-coroutines-core" &&
                   dep.version == "1.9.0";
        });
    EXPECT_TRUE(hasCoroutines);

    std::filesystem::remove_all(tempDir);
}

TEST(ProjectAnalyzerTests, RegistryDetectsSelfRepository) {
    synapse::core::filesystem::LocalFileSystem fs;
    synapse::core::project::ProjectAnalyzerRegistry registry;
    registry.registerAnalyzer(std::make_unique<synapse::core::project::CMakeProjectAnalyzer>(fs));
    registry.registerAnalyzer(std::make_unique<synapse::core::project::GradleProjectAnalyzer>(fs));

    const auto meta = registry.analyzeWorkspace(SYNAPSE_SOURCE_DIR);
    EXPECT_EQ(meta.projectName, "synapseCode");
    EXPECT_EQ(meta.buildSystem, synapse::core::project::BuildSystem::CMake);
    EXPECT_EQ(meta.ecosystem, synapse::core::project::ProjectEcosystem::Cpp);
    EXPECT_EQ(meta.languageStandard, "C++20");
    EXPECT_GE(meta.targets.size(), 3U);
}

}
