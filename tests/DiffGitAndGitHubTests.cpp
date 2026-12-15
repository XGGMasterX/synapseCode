#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/BuiltInAgentTools.hpp"
#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/diff/LineDiffEngine.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/git/GitCliService.hpp"
#include "synapse/core/github/GhCliGitHubService.hpp"
#include "synapse/core/process/PosixProcessRunner.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

#include <filesystem>
#include <gtest/gtest.h>

namespace {

TEST(DiffGitAndGitHubTests, ComputesLineDiffAndSupportsPartialLineToggle) {
    const std::string base =
        "int a = 1;\n"
        "int b = 2;\n"
        "int c = 3;\n";
    const std::string proposed =
        "int a = 1;\n"
        "int b = 20;\n"
        "int extra = 99;\n"
        "int c = 3;\n";

    auto diff = synapse::core::diff::LineDiffEngine::compute(base, proposed);
    ASSERT_EQ(diff.hunks.size(), 1U);
    EXPECT_EQ(diff.buildResultText(), proposed);

    for (auto& line : diff.lines) {
        if (line.kind == synapse::core::diff::DiffLineKind::Removed && line.text == "int b = 2;") {
            line.included = true;
        }
        if (line.kind == synapse::core::diff::DiffLineKind::Added && line.text == "int b = 20;") {
            line.included = false;
        }
    }

    const std::string expectedPartial =
        "int a = 1;\n"
        "int b = 2;\n"
        "int extra = 99;\n"
        "int c = 3;\n";
    EXPECT_EQ(diff.buildResultText(), expectedPartial);
}

TEST(DiffGitAndGitHubTests, StagesAgentPatchForReviewAndAppliesPartialSelection) {
    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_agent_review_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir);
    const auto filePath = tempDir / "main.cpp";

    synapse::core::events::EventBus bus;
    synapse::core::filesystem::LocalFileSystem fs;
    ASSERT_TRUE(fs.writeText(filePath, "line1\noldA\noldB\nline4\n"));

    synapse::core::project::ProjectAnalyzerRegistry analyzers;
    analyzers.registerAnalyzer(std::make_unique<synapse::core::project::CMakeProjectAnalyzer>(fs));
    synapse::core::project::WorkspaceService workspace(fs, analyzers, &bus);
    ASSERT_TRUE(workspace.openWorkspace(tempDir));

    synapse::core::editor::EditorService editor(fs, &bus);
    synapse::core::diff::AgentChangeReviewService review(fs, &editor, &bus);
    synapse::core::ax::AgentToolRegistry tools(&bus);
    synapse::core::ax::registerBuiltInAgentTools(tools, fs, workspace, &editor, &review);

    const auto res = tools.execute("code.patch", {
        {"path", "main.cpp"},
        {"oldText", "oldA\noldB"},
        {"newText", "newA\nnewB"},
    });
    ASSERT_TRUE(res.ok);
    ASSERT_TRUE(review.hasPendingReview(filePath));
    EXPECT_EQ(fs.readText(filePath).value_or(""), "line1\noldA\noldB\nline4\n");

    const auto* pending = review.getReview(filePath);
    ASSERT_NE(pending, nullptr);
    for (std::size_t i = 0; i < pending->diff.lines.size(); ++i) {
        const auto& l = pending->diff.lines[i];
        if (l.kind == synapse::core::diff::DiffLineKind::Removed && l.text == "oldB") {
            ASSERT_TRUE(review.toggleLine(filePath, i));
        }
        if (l.kind == synapse::core::diff::DiffLineKind::Added && l.text == "newB") {
            ASSERT_TRUE(review.toggleLine(filePath, i));
        }
    }

    ASSERT_TRUE(review.applyReview(filePath));
    EXPECT_FALSE(review.hasPendingReview(filePath));
    EXPECT_EQ(fs.readText(filePath).value_or(""), "line1\noldB\nnewA\nline4\n");

    std::filesystem::remove_all(tempDir);
}

TEST(DiffGitAndGitHubTests, ParsesGitPorcelainStatusesAndInspectsRepo) {
    const std::string porcelain =
        "## main...origin/main [ahead 2, behind 1]\n"
        " M src/app.cpp\n"
        "?? src/new_file.cpp\n"
        " D src/removed.cpp\n"
        "A  src/staged_new.cpp\n";

    const auto parsed = synapse::core::git::GitCliService::parsePorcelainOutput("/repo", porcelain);
    EXPECT_TRUE(parsed.isRepo);
    EXPECT_EQ(parsed.branch, "main");
    EXPECT_EQ(parsed.ahead, 2);
    EXPECT_EQ(parsed.behind, 1);
    ASSERT_EQ(parsed.files.size(), 4U);
    EXPECT_EQ(parsed.statusByRelativePath.at("src/app.cpp"), synapse::core::git::GitFileState::Modified);
    EXPECT_EQ(parsed.statusByRelativePath.at("src/new_file.cpp"), synapse::core::git::GitFileState::Created);
    EXPECT_EQ(parsed.statusByRelativePath.at("src/removed.cpp"), synapse::core::git::GitFileState::Deleted);
    EXPECT_EQ(parsed.statusByRelativePath.at("src/staged_new.cpp"), synapse::core::git::GitFileState::Created);

    synapse::core::process::PosixProcessRunner runner;
    synapse::core::git::GitCliService git(runner);
    const auto live = git.refresh(SYNAPSE_SOURCE_DIR);
    EXPECT_TRUE(live.isRepo);
    EXPECT_FALSE(live.branch.empty());
}

TEST(DiffGitAndGitHubTests, ParsesGitHubJsonResponses) {
    const std::string prJson = R"([
        {"number": 7, "title": "Add diff view", "state": "OPEN", "author": {"login": "dev"},
         "headRefName": "feat/diff", "baseRefName": "main", "url": "https://github.com/o/r/pull/7", "isDraft": false}
    ])";
    const auto prs = synapse::core::github::GhCliGitHubService::parsePullRequestsJson(prJson);
    ASSERT_EQ(prs.size(), 1U);
    EXPECT_EQ(prs[0].number, 7);
    EXPECT_EQ(prs[0].author, "dev");
    EXPECT_EQ(prs[0].headBranch, "feat/diff");

    const std::string runJson = R"([
        {"databaseId": 42, "name": "CI", "status": "completed", "conclusion": "success",
         "headBranch": "main", "url": "https://github.com/o/r/actions/runs/42"}
    ])";
    const auto runs = synapse::core::github::GhCliGitHubService::parseWorkflowRunsJson(runJson);
    ASSERT_EQ(runs.size(), 1U);
    EXPECT_EQ(runs[0].id, "42");
    EXPECT_EQ(runs[0].conclusion, "success");
}

}
