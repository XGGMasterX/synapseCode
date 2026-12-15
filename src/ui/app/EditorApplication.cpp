#include "synapse/ui/app/EditorApplication.hpp"
#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/BuiltInAgentTools.hpp"
#include "synapse/core/ax/CliBridgeAgentProvider.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/i18n/JsonLocalizationService.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/GradleProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/syntax/SyntaxTokenizer.hpp"
#include "synapse/ui/app/WindowHost.hpp"
#include "synapse/ui/layout/ResponsiveLayout.hpp"
#include "synapse/ui/theme/ThemeEngine.hpp"
#include "synapse/ui/views/AxAssistantView.hpp"
#include "synapse/ui/views/CodeEditorView.hpp"
#include "synapse/ui/views/ExplorerView.hpp"
#include "synapse/ui/views/ProjectInspectorView.hpp"
#include "synapse/ui/views/StatusBarView.hpp"
#include "synapse/ui/views/TopBarView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <imgui.h>
#include <iostream>
#include <memory>

namespace synapse::ui::app {

EditorApplication::EditorApplication(std::filesystem::path initialWorkspace)
    : initialWorkspace_(std::move(initialWorkspace)) {}

std::filesystem::path EditorApplication::resolveI18nDirectory() {
    std::error_code ec;
    const auto cwd = std::filesystem::current_path(ec);
    const std::filesystem::path candidates[] = {
        cwd / "resources" / "i18n",
        cwd / "build" / "resources" / "i18n",
        cwd.parent_path() / "resources" / "i18n",
    };
    for (const auto& candidate : candidates) {
        if (std::filesystem::is_directory(candidate, ec)) {
            return candidate;
        }
    }
    return cwd / "resources" / "i18n";
}

int EditorApplication::run() {
    core::events::EventBus eventBus;
    core::filesystem::LocalFileSystem fileSystem;
    core::i18n::JsonLocalizationService i18n(fileSystem, &eventBus);
    i18n.loadDirectory(resolveI18nDirectory());

    core::project::ProjectAnalyzerRegistry analyzerRegistry;
    analyzerRegistry.registerAnalyzer(std::make_unique<core::project::CMakeProjectAnalyzer>(fileSystem));
    analyzerRegistry.registerAnalyzer(std::make_unique<core::project::GradleProjectAnalyzer>(fileSystem));

    core::project::WorkspaceService workspaceService(fileSystem, analyzerRegistry, &eventBus);
    workspaceService.openWorkspace(initialWorkspace_);
    if (!workspaceService.config().locale.empty()) {
        i18n.setLocale(workspaceService.config().locale);
    }

    core::editor::EditorService editorService(fileSystem, &eventBus);
    core::syntax::SyntaxTokenizerRegistry syntaxRegistry;
    core::ax::AgentToolRegistry toolRegistry(&eventBus);
    core::ax::registerBuiltInAgentTools(toolRegistry, fileSystem, workspaceService, &editorService);
    core::ax::CliBridgeAgentProvider agentProvider(workspaceService);

    theme::ThemeEngine theme;
    WindowHost windowHost;
    if (!windowHost.initialize("SynapseCode", 1440, 880, theme)) {
        std::cerr << "Failed to initialize desktop window host.\n";
        return 1;
    }

    widgets::BoxWidgets boxes(theme);
    layout::ResponsiveLayout responsiveLayout;

    views::TopBarState topBarState;
    topBarState.workspaceInput = workspaceService.rootPath().generic_string();
    topBarState.statusBanner = i18n.translate("status.workspace_ready");

    views::TopBarView topBarView(i18n, workspaceService, editorService, boxes, theme);
    views::ExplorerView explorerView(
        i18n,
        workspaceService,
        editorService,
        boxes,
        theme,
        [&]() {
            if (topBarState.breakpoint == layout::Breakpoint::Compact) {
                topBarState.compactTab = layout::CompactTab::Editor;
            }
        });
    views::CodeEditorView codeEditorView(i18n, editorService, syntaxRegistry, boxes, theme);
    views::ProjectInspectorView projectView(i18n, workspaceService, boxes, theme);
    views::AxAssistantView axView(i18n, workspaceService, editorService, toolRegistry, agentProvider, boxes, theme);
    views::StatusBarView statusBarView(i18n, workspaceService, editorService, boxes, theme);

    windowHost.runLoop([&]() {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
            if (editorService.saveActive() && editorService.activeDocument() != nullptr) {
                topBarState.statusBanner = i18n.format(
                    "status.file_saved",
                    {{"file", editorService.activeDocument()->displayName()}});
            }
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) {
            editorService.undo();
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) {
            editorService.redo();
        }

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);

        const ImGuiWindowFlags rootFlags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

        const auto metrics = responsiveLayout.compute(
            viewport->WorkSize,
            topBarState.showLeftPanel,
            topBarState.showRightPanel);
        topBarState.breakpoint = metrics.breakpoint;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(metrics.outerPadding, metrics.outerPadding));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(metrics.gap, metrics.gap));

        if (ImGui::Begin("##SynapseRootWindow", nullptr, rootFlags)) {
            topBarView.render(ImVec2(0.0f, metrics.topBarHeight), topBarState);

            if (metrics.breakpoint == layout::Breakpoint::Compact) {
                const ImVec2 fullSize(metrics.centerColumnWidth, metrics.workspaceHeight);
                switch (topBarState.compactTab) {
                    case layout::CompactTab::Explorer:
                        explorerView.render(fullSize);
                        break;
                    case layout::CompactTab::Project:
                        projectView.render(fullSize);
                        break;
                    case layout::CompactTab::Ax:
                        axView.render(fullSize);
                        break;
                    case layout::CompactTab::Editor:
                    default:
                        codeEditorView.render(fullSize);
                        break;
                }
            } else {
                if (topBarState.showLeftPanel) {
                    ImGui::BeginGroup();
                    const float switcherH = 34.0f;
                    const float halfW = (metrics.leftColumnWidth - metrics.gap) * 0.5f;
                    if (boxes.boxToggle(i18n.translate("topbar.explorer") + "##LeftExp",
                                        !topBarState.leftShowsProject, ImVec2(halfW, switcherH))) {
                        topBarState.leftShowsProject = false;
                    }
                    ImGui::SameLine();
                    if (boxes.boxToggle(i18n.translate("topbar.project") + "##LeftProj",
                                        topBarState.leftShowsProject, ImVec2(halfW, switcherH))) {
                        topBarState.leftShowsProject = true;
                    }

                    const float bodyH = metrics.workspaceHeight - switcherH - metrics.gap;
                    if (topBarState.leftShowsProject) {
                        projectView.render(ImVec2(metrics.leftColumnWidth, bodyH));
                    } else {
                        explorerView.render(ImVec2(metrics.leftColumnWidth, bodyH));
                    }
                    ImGui::EndGroup();
                    ImGui::SameLine();
                }

                codeEditorView.render(ImVec2(metrics.centerColumnWidth, metrics.workspaceHeight));

                if (topBarState.showRightPanel) {
                    ImGui::SameLine();
                    axView.render(ImVec2(metrics.rightColumnWidth, metrics.workspaceHeight));
                }
            }

            statusBarView.render(
                ImVec2(0.0f, metrics.statusBarHeight),
                metrics.breakpoint,
                codeEditorView.cursorPosition(),
                topBarState.statusBanner);
        }
        ImGui::End();

        ImGui::PopStyleVar(2);
    });

    return 0;
}

}
