#include "synapse/ui/app/EditorApplication.hpp"
#include "synapse/cli/CliDispatcher.hpp"
#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/BuiltInAgentTools.hpp"
#include "synapse/core/ax/CliBridgeAgentProvider.hpp"
#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/build/BuildRunners.hpp"
#include "synapse/core/build/ToolchainDetectors.hpp"
#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/events/Events.hpp"
#include "synapse/core/filesystem/DirectoryWatcher.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/git/GitCliService.hpp"
#include "synapse/core/github/GhCliGitHubService.hpp"
#include "synapse/core/i18n/JsonLocalizationService.hpp"
#include "synapse/core/ipc/MainThreadDispatcher.hpp"
#include "synapse/core/ipc/UnixSocketIpc.hpp"
#include "synapse/core/plugins/PluginManager.hpp"
#include "synapse/core/process/PosixProcessRunner.hpp"
#include "synapse/core/project/CMakeProjectAnalyzer.hpp"
#include "synapse/core/project/GradleProjectAnalyzer.hpp"
#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/syntax/SyntaxTokenizer.hpp"
#include "synapse/core/theme/JsonThemeService.hpp"
#include "synapse/ui/app/WindowHost.hpp"
#include "synapse/ui/layout/ResponsiveLayout.hpp"
#include "synapse/ui/theme/ThemeEngine.hpp"
#include "synapse/ui/views/ActivityBarView.hpp"
#include "synapse/ui/views/AxAssistantView.hpp"
#include "synapse/ui/views/BottomPanelView.hpp"
#include "synapse/ui/views/CodeEditorView.hpp"
#include "synapse/ui/views/ExplorerView.hpp"
#include "synapse/ui/views/ProjectInspectorView.hpp"
#include "synapse/ui/views/SearchView.hpp"
#include "synapse/ui/views/SourceControlView.hpp"
#include "synapse/ui/views/StatusBarView.hpp"
#include "synapse/ui/views/ThemeSettingsView.hpp"
#include "synapse/ui/views/TopBarView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <algorithm>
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
    core::process::PosixProcessRunner processRunner;
    core::git::GitCliService gitService(processRunner, &eventBus);
    core::github::GhCliGitHubService githubService(processRunner);

    core::i18n::JsonLocalizationService i18n(fileSystem, &eventBus);
    const auto i18nDir = resolveI18nDirectory();
    i18n.loadDirectory(i18nDir);

    core::theme::JsonThemeService themeService(fileSystem, &eventBus);
    themeService.loadThemesDirectory(i18nDir.parent_path() / "themes");

    core::project::ProjectAnalyzerRegistry analyzerRegistry;
    analyzerRegistry.registerAnalyzer(std::make_unique<core::project::CMakeProjectAnalyzer>(fileSystem));
    analyzerRegistry.registerAnalyzer(std::make_unique<core::project::GradleProjectAnalyzer>(fileSystem));

    core::project::WorkspaceService workspaceService(fileSystem, analyzerRegistry, &eventBus);
    workspaceService.openWorkspace(initialWorkspace_);
    if (!workspaceService.config().locale.empty()) {
        i18n.setLocale(workspaceService.config().locale);
    }
    if (!workspaceService.config().theme.empty()) {
        themeService.setTheme(workspaceService.config().theme);
    }
    themeService.loadWorkspaceOverrides(workspaceService.rootPath());
    gitService.refresh(workspaceService.rootPath());

    core::editor::EditorService editorService(fileSystem, &eventBus);
    core::diff::AgentChangeReviewService reviewService(fileSystem, &editorService, &eventBus);
    core::build::ToolchainDetectorRegistry toolchainRegistry;
    toolchainRegistry.registerDetector(std::make_unique<core::build::CMakeToolchainDetector>(fileSystem));
    toolchainRegistry.registerDetector(std::make_unique<core::build::GradleToolchainDetector>(fileSystem));
    core::build::AsyncBuildService buildService(processRunner, toolchainRegistry, workspaceService, &eventBus);
    buildService.registerRunner(std::make_unique<core::build::CMakeBuildRunner>(fileSystem));
    buildService.registerRunner(std::make_unique<core::build::GradleBuildRunner>(fileSystem));

    core::syntax::SyntaxTokenizerRegistry syntaxRegistry;
    core::ax::AgentToolRegistry toolRegistry(&eventBus);
    core::ax::registerBuiltInAgentTools(
        toolRegistry,
        fileSystem,
        workspaceService,
        &editorService,
        &reviewService,
        &gitService,
        &githubService,
        &buildService,
        &themeService);
    core::plugins::PluginManager pluginManager(
        fileSystem,
        workspaceService,
        editorService,
        &reviewService,
        &toolRegistry);
    pluginManager.discoverAndLoad(
        core::plugins::PluginManager::defaultSearchDirectories(workspaceService.rootPath()));
    core::ax::CliBridgeAgentProvider agentProvider(workspaceService);
    cli::CliDispatcher cliDispatcher(workspaceService, toolRegistry);
    core::ipc::MainThreadDispatcher mainDispatcher;
    core::ipc::UnixSocketIpcServer ipcServer;

    auto startWorkspaceIpc = [&](const std::filesystem::path& wsRoot) {
        if (wsRoot.empty()) {
            return;
        }
        const auto sockPath = core::ipc::UnixSocketIpcServer::defaultSocketPath(wsRoot);
        ipcServer.start(sockPath, [&](const nlohmann::json& req) -> nlohmann::json {
            const std::string method = req.value("method", "");
            if (method == "ping") {
                return {{"ok", true}, {"workspace", wsRoot.generic_string()}};
            }
            if (method == "ax.exec") {
                const std::string tool = req.value("tool", "");
                const nlohmann::json args = req.contains("args") ? req["args"] : nlohmann::json::object();
                return mainDispatcher.invokeSync([&]() -> nlohmann::json {
                    return toolRegistry.execute(tool, args).toJson();
                });
            }
            return {{"ok", false}, {"error", "Unsupported IPC method: " + method}};
        });
    };
    startWorkspaceIpc(workspaceService.rootPath());

    eventBus.subscribe<core::events::DocumentSavedEvent>(
        [&](const core::events::DocumentSavedEvent&) {
            gitService.refresh(workspaceService.rootPath());
        });
    eventBus.subscribe<core::events::WorkspaceLoadedEvent>(
        [&](const core::events::WorkspaceLoadedEvent& ev) {
            gitService.refresh(ev.rootPath);
            if (ipcServer.socketPath() != core::ipc::UnixSocketIpcServer::defaultSocketPath(ev.rootPath)) {
                startWorkspaceIpc(ev.rootPath);
            }
        });

    theme::ThemeEngine theme;
    theme.applyTheme(themeService.activeTheme());
    WindowHost windowHost;
    if (!windowHost.initialize("SynapseCode", 1380, 860, theme)) {
        std::cerr << "Failed to initialize desktop window host.\n";
        return 1;
    }

    eventBus.subscribe<core::events::ThemeChangedEvent>(
        [&](const core::events::ThemeChangedEvent&) {
            theme.applyTheme(themeService.activeTheme());
        });

    widgets::BoxWidgets boxes(theme);
    layout::ResponsiveLayout responsiveLayout;

    views::WorkbenchState state;
    state.workspaceInput = workspaceService.rootPath().generic_string();

    views::BottomPanelView bottomPanelView(i18n, cliDispatcher, toolRegistry, buildService, boxes, theme);

    auto triggerBuild = [&](core::build::BuildAction action) {
        state.showBottomPanel = true;
        bottomPanelView.focusBuildTab();
        buildService.startAsync(action);
    };

    views::TopBarView topBarView(
        i18n,
        workspaceService,
        editorService,
        buildService,
        &pluginManager,
        boxes,
        theme,
        triggerBuild);
    views::ActivityBarView activityBarView(i18n, boxes);
    views::CodeEditorView codeEditorView(
        i18n,
        workspaceService,
        editorService,
        reviewService,
        syntaxRegistry,
        boxes,
        theme,
        [&]() { gitService.refresh(workspaceService.rootPath()); });
    views::ExplorerView explorerView(
        i18n,
        fileSystem,
        workspaceService,
        editorService,
        reviewService,
        gitService,
        boxes,
        theme,
        [&]() {
            if (state.breakpoint == layout::Breakpoint::Compact) {
                state.compactTab = layout::CompactTab::Editor;
            }
        });
    core::filesystem::InotifyDirectoryWatcher dirWatcher;
    double lastPeriodicSync = 0.0;
    views::SearchView searchView(
        i18n,
        workspaceService,
        editorService,
        toolRegistry,
        boxes,
        theme,
        [&](std::size_t line) {
            codeEditorView.jumpToLine(line);
            if (state.breakpoint == layout::Breakpoint::Compact) {
                state.compactTab = layout::CompactTab::Editor;
            }
        });
    views::SourceControlView sourceControlView(
        i18n,
        fileSystem,
        workspaceService,
        editorService,
        reviewService,
        gitService,
        githubService,
        boxes,
        theme,
        [&]() {
            if (state.breakpoint == layout::Breakpoint::Compact) {
                state.compactTab = layout::CompactTab::Editor;
            }
        });
    views::ProjectInspectorView projectView(i18n, fileSystem, workspaceService, buildService, boxes, theme, triggerBuild);
    views::AxAssistantView axView(
        i18n,
        workspaceService,
        editorService,
        toolRegistry,
        agentProvider,
        &ipcServer,
        boxes,
        theme);
    views::StatusBarView statusBarView(
        i18n,
        workspaceService,
        editorService,
        gitService,
        reviewService,
        buildService,
        boxes,
        theme);
    views::ThemeSettingsView themeSettingsView(i18n, workspaceService, themeService, theme, boxes);

    windowHost.runLoop([&]() {
        mainDispatcher.drain();
        if (explorerView.consumeWatchListDirty()) {
            dirWatcher.syncWatchedDirectories(explorerView.watchedDirectories());
        }
        const double now = ImGui::GetTime();
        const bool fsChanged = dirWatcher.pollChanges();
        if (fsChanged || (now - lastPeriodicSync) >= 2.0) {
            lastPeriodicSync = now;
            explorerView.invalidateCache();
            if (fsChanged) {
                dirWatcher.syncWatchedDirectories(explorerView.watchedDirectories());
                gitService.refresh(workspaceService.rootPath());
            }
        }
        const ImGuiIO& io = ImGui::GetIO();
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
            if (editorService.saveActive() && editorService.activeDocument() != nullptr) {
                state.statusBanner = i18n.format(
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
        if (io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_I)) {
            const auto res = pluginManager.executeActiveFormat();
            if (!res.ok) {
                state.statusBanner = res.error;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_F7)) {
            triggerBuild(core::build::BuildAction::Build);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_F5)) {
            if (io.KeyShift) {
                buildService.stop();
            } else {
                triggerBuild(core::build::BuildAction::Run);
            }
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
            state.showLeftSidebar,
            state.showRightSidebar,
            state.showBottomPanel,
            state.leftSidebarWidth,
            state.rightSidebarWidth,
            state.bottomPanelHeight);
        state.breakpoint = metrics.breakpoint;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(metrics.outerPadding, metrics.outerPadding));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, metrics.gap));

        if (ImGui::Begin("##SynapseRootWindow", nullptr, rootFlags)) {
            topBarView.render(ImVec2(0.0f, metrics.topBarHeight), state);

            activityBarView.render(ImVec2(metrics.activityBarWidth, metrics.workspaceHeight), state);
            ImGui::SameLine(0.0f, metrics.gap);

            if (metrics.breakpoint == layout::Breakpoint::Compact) {
                const ImVec2 fullSize(metrics.centerColumnWidth, metrics.workspaceHeight);
                switch (state.compactTab) {
                    case layout::CompactTab::Explorer:
                        explorerView.render(fullSize);
                        break;
                    case layout::CompactTab::Search:
                        searchView.render(fullSize);
                        break;
                    case layout::CompactTab::SourceControl:
                        sourceControlView.render(fullSize);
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
                if (state.showLeftSidebar) {
                    const ImVec2 leftSize(metrics.leftColumnWidth, metrics.workspaceHeight);
                    switch (state.leftSection) {
                        case views::SidebarSection::Search:
                            searchView.render(leftSize);
                            break;
                        case views::SidebarSection::SourceControl:
                            sourceControlView.render(leftSize);
                            break;
                        case views::SidebarSection::Project:
                            projectView.render(leftSize);
                            break;
                        case views::SidebarSection::Explorer:
                        default:
                            explorerView.render(leftSize);
                            break;
                    }

                    ImGui::SameLine(0.0f, 0.0f);
                    float deltaX = 0.0f;
                    if (boxes.verticalSplitter("##LeftSplitter", metrics.workspaceHeight, deltaX)) {
                        state.leftSidebarWidth = std::clamp(state.leftSidebarWidth + deltaX, 180.0f, 420.0f);
                    }
                    ImGui::SameLine(0.0f, 0.0f);
                }

                ImGui::BeginGroup();
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
                codeEditorView.render(ImVec2(metrics.centerColumnWidth, metrics.editorHeight));
                if (state.showBottomPanel) {
                    float deltaY = 0.0f;
                    if (boxes.horizontalSplitter("##BottomSplitter", metrics.centerColumnWidth, deltaY)) {
                        state.bottomPanelHeight = std::clamp(state.bottomPanelHeight - deltaY, 100.0f, 420.0f);
                    }
                    bottomPanelView.render(ImVec2(metrics.centerColumnWidth, metrics.bottomPanelHeight));
                }
                ImGui::PopStyleVar();
                ImGui::EndGroup();

                if (state.showRightSidebar) {
                    ImGui::SameLine(0.0f, 0.0f);
                    float deltaX = 0.0f;
                    if (boxes.verticalSplitter("##RightSplitter", metrics.workspaceHeight, deltaX)) {
                        state.rightSidebarWidth = std::clamp(state.rightSidebarWidth - deltaX, 240.0f, 480.0f);
                    }
                    ImGui::SameLine(0.0f, 0.0f);
                    axView.render(ImVec2(metrics.rightColumnWidth, metrics.workspaceHeight));
                }
            }

            statusBarView.render(
                ImVec2(0.0f, metrics.statusBarHeight),
                metrics.breakpoint,
                codeEditorView.cursorPosition(),
                state.statusBanner);
        }
        ImGui::End();

        themeSettingsView.renderModal(state.showThemeSettings);

        ImGui::PopStyleVar(2);
    }, &theme);

    mainDispatcher.cancelAll();
    ipcServer.stop();
    return 0;
}

}
