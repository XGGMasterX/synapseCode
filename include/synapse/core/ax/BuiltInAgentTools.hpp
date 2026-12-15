#pragma once

#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

namespace synapse::core::ax {

void registerBuiltInAgentTools(
    AgentToolRegistry& registry,
    const filesystem::IFileSystem& fileSystem,
    project::WorkspaceService& workspaceService,
    editor::EditorService* editorService = nullptr);

}
