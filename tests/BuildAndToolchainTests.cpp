#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/build/BuildRunners.hpp"
#include "synapse/core/build/ToolchainDetectors.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/process/PosixProcessRunner.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/GradleProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

#include <algorithm>
#include <filesystem>
#include <gtest/gtest.h>

namespace {

TEST(BuildAndToolchainTests, ParsesCMakePresetsAndCacheAndLimitsParallelJobs) {
    synapse::core::build::ToolchainInfo info;
    synapse::core::build::CMakeToolchainDetector::parsePresetsToolchain(
        R"({"configurePresets":[{"name":"ninja-clang","generator":"Ninja","cacheVariables":{"CMAKE_CXX_COMPILER":"clang++"}}]})",
        "ninja-clang",
        info);
    EXPECT_EQ(info.activePreset, "ninja-clang");
    EXPECT_EQ(info.detectedGenerator, "Ninja");
    EXPECT_EQ(info.detectedCompiler, "clang++");

    synapse::core::build::CMakeToolchainDetector::parseCMakeCache(
        "CMAKE_GENERATOR:INTERNAL=Ninja\n"
        "CMAKE_CXX_COMPILER:FILEPATH=/usr/bin/g++\n",
        info);
    EXPECT_EQ(info.detectedCompiler, "/usr/bin/g++");
    EXPECT_EQ(info.source, "CMakeCache.txt");

    synapse::core::filesystem::LocalFileSystem fs;
    synapse::core::build::CMakeBuildRunner runner(fs);
    synapse::core::project::ProjectMetadata meta;
    meta.buildSystem = synapse::core::project::BuildSystem::CMake;
    synapse::core::project::WorkspaceConfig cfg;
    cfg.buildDirectory = "build";
    cfg.activeTarget = "synapse-cli";
    cfg.maxParallelJobs = 3;

    const auto plan = runner.plan(synapse::core::build::BuildAction::Build, SYNAPSE_SOURCE_DIR, meta, cfg, info);
    ASSERT_TRUE(plan.valid);
    EXPECT_NE(std::find(plan.args.begin(), plan.args.end(), "--parallel"), plan.args.end());
    EXPECT_NE(std::find(plan.args.begin(), plan.args.end(), "3"), plan.args.end());
    EXPECT_NE(std::find(plan.args.begin(), plan.args.end(), "synapse-cli"), plan.args.end());
}

TEST(BuildAndToolchainTests, DetectsGradleWrapperAndBuildsWorkerLimitedPlan) {
    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_gradle_toolchain_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir);

    synapse::core::filesystem::LocalFileSystem fs;
    ASSERT_TRUE(fs.writeText(tempDir / "gradlew", "#!/bin/sh\n"));

    synapse::core::project::ProjectMetadata meta;
    meta.buildSystem = synapse::core::project::BuildSystem::Gradle;
    meta.languageStandard = "JVM 21";
    synapse::core::project::WorkspaceConfig cfg;
    cfg.maxParallelJobs = 2;

    synapse::core::build::GradleToolchainDetector detector(fs);
    const auto tc = detector.detect(tempDir, meta, cfg);
    EXPECT_FALSE(tc.source.empty());
    EXPECT_EQ(tc.buildToolExecutable, (tempDir / "gradlew").string());

    synapse::core::build::GradleBuildRunner runner(fs);
    const auto plan = runner.plan(synapse::core::build::BuildAction::Build, tempDir, meta, cfg, tc);
    ASSERT_TRUE(plan.valid);
    EXPECT_NE(std::find(plan.args.begin(), plan.args.end(), "--max-workers=2"), plan.args.end());

    std::filesystem::remove_all(tempDir);
}

TEST(BuildAndToolchainTests, DetectsLiveToolchainForSelfRepository) {
    synapse::core::filesystem::LocalFileSystem fs;
    synapse::core::process::PosixProcessRunner proc;
    synapse::core::project::ProjectAnalyzerRegistry analyzers;
    analyzers.registerAnalyzer(std::make_unique<synapse::core::project::CMakeProjectAnalyzer>(fs));
    synapse::core::project::WorkspaceService workspace(fs, analyzers);
    ASSERT_TRUE(workspace.openWorkspace(SYNAPSE_SOURCE_DIR));

    synapse::core::build::ToolchainDetectorRegistry tcReg;
    tcReg.registerDetector(std::make_unique<synapse::core::build::CMakeToolchainDetector>(fs));
    synapse::core::build::AsyncBuildService buildSvc(proc, tcReg, workspace);
    buildSvc.registerRunner(std::make_unique<synapse::core::build::CMakeBuildRunner>(fs));

    const auto tc = buildSvc.detectToolchain();
    EXPECT_EQ(tc.buildSystem, synapse::core::project::BuildSystem::CMake);
    EXPECT_FALSE(tc.detectedCompiler.empty());
    EXPECT_FALSE(tc.detectedGenerator.empty());
}

}
