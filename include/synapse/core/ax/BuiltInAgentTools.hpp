#pragma once

#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/git/IGitService.hpp"
#include "synapse/core/github/IGitHubService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/theme/IThemeService.hpp"

namespace synapse::core::ax {

void registerBuiltInAgentTools(
    AgentToolRegistry& registry,
    const filesystem::IFileSystem& fileSystem,
    project::WorkspaceService& workspaceService,
    editor::EditorService* editorService = nullptr,
    diff::AgentChangeReviewService* reviewService = nullptr,
    git::IGitService* gitService = nullptr,
    github::IGitHubService* githubService = nullptr,
    build::AsyncBuildService* buildService = nullptr,
    theme::IThemeService* themeService = nullptr);

}
