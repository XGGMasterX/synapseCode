#include "synapse/ui/app/EditorApplication.hpp"
#include "synapse/cli/CliDispatcher.hpp"
#include "synapse/core/ax/AgentToolRegistry.hpp"
#include "synapse/core/ax/BuiltInAgentTools.hpp"
#include "synapse/core/ax/CliBridgeAgentProvider.hpp"
#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/build/BuildRunners.hpp"
#include "synapse/core/build/ToolchainDetectors.hpp"
#include "synapse/core/config/UserPreferencesService.hpp"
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
#include "synapse/core/ipc/LocalIpcFactory.hpp"
#include "synapse/core/platform/PlatformUtils.hpp"
#include "synapse/core/plugins/PluginManager.hpp"
#include "synapse/core/process/ProcessRunnerFactory.hpp"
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
#include "synapse/ui/views/MainMenuView.hpp"
#include "synapse/ui/views/ProjectInspectorView.hpp"
#include "synapse/ui/views/SearchView.hpp"
#include "synapse/ui/views/SourceControlView.hpp"
#include "synapse/ui/views/StatusBarView.hpp"
#include "synapse/ui/views/ThemeSettingsView.hpp"
#include "synapse/ui/views/TopBarView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"
#include "synapse/ui/widgets/FolderPickerModal.hpp"

#include <algorithm>
#include <atomic>
#include <imgui.h>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace synapse::ui::app {

EditorApplication::EditorApplication(std::filesystem::path initialWorkspace)
    : initialWorkspace_(std::move(initialWorkspace)) {}

std::filesystem::path EditorApplication::resolveI18nDirectory() {
    return core::platform::resolveResourcesDirectory() / "i18n";
}

int EditorApplication::run() {
    core::events::EventBus eventBus;
    core::filesystem::LocalFileSystem fileSystem;
    auto processRunner = core::process::createDefaultProcessRunner();
    core::git::GitCliService gitService(*processRunner, &eventBus);
    core::github::GhCliGitHubService githubService(*processRunner);

    core::i18n::JsonLocalizationService i18n(fileSystem, &eventBus);
    const auto i18nDir = resolveI18nDirectory();
    i18n.loadDirectory(i18nDir);

    core::theme::JsonThemeService themeService(fileSystem, &eventBus);
    themeService.loadThemesDirectory(i18nDir.parent_path() / "themes");

    core::config::UserPreferencesService userPrefs(fileSystem);
    userPrefs.load();
    if (!userPrefs.preferences().locale.empty()) {
        i18n.setLocale(userPrefs.preferences().locale);
    }
    if (!userPrefs.preferences().theme.empty()) {
        themeService.setTheme(userPrefs.preferences().theme);
    }

    core::project::ProjectAnalyzerRegistry analyzerRegistry;
    analyzerRegistry.registerAnalyzer(std::make_unique<core::project::CMakeProjectAnalyzer>(fileSystem));
    analyzerRegistry.registerAnalyzer(std::make_unique<core::project::GradleProjectAnalyzer>(fileSystem));

    core::project::WorkspaceService workspaceService(fileSystem, analyzerRegistry, &eventBus);
    bool openedInitialWorkspace = false;
    if (!initialWorkspace_.empty() && fileSystem.isDirectory(initialWorkspace_)) {
        openedInitialWorkspace = workspaceService.openWorkspace(initialWorkspace_);
    } else if (userPrefs.preferences().reopenLastProject &&
               !userPrefs.preferences().lastWorkspace.empty() &&
               fileSystem.isDirectory(userPrefs.preferences().lastWorkspace)) {
        openedInitialWorkspace = workspaceService.openWorkspace(
            userPrefs.preferences().lastWorkspace,
            userPrefs.preferences().lastProjectRoot);
    }

    if (openedInitialWorkspace) {
        if (!workspaceService.config().locale.empty()) {
            i18n.setLocale(workspaceService.config().locale);
        }
        if (!workspaceService.config().theme.empty()) {
            themeService.setTheme(workspaceService.config().theme);
        }
        themeService.loadWorkspaceOverrides(workspaceService.rootPath());
        gitService.refresh(workspaceService.rootPath());
        userPrefs.recordProjectOpened(
            workspaceService.rootPath(),
            workspaceService.config().projectRoot,
            workspaceService.metadata().projectName,
            core::project::toString(workspaceService.metadata().ecosystem));
    }

    core::editor::EditorService editorService(fileSystem, &eventBus);
    core::diff::AgentChangeReviewService reviewService(fileSystem, &editorService, &eventBus);
    core::build::ToolchainDetectorRegistry toolchainRegistry;
    toolchainRegistry.registerDetector(std::make_unique<core::build::CMakeToolchainDetector>(fileSystem));
    toolchainRegistry.registerDetector(std::make_unique<core::build::GradleToolchainDetector>(fileSystem));
    core::build::AsyncBuildService buildService(*processRunner, toolchainRegistry, workspaceService, &eventBus);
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
    auto ipcServer = core::ipc::createDefaultIpcServer();

    auto startWorkspaceIpc = [&](const std::filesystem::path& wsRoot) {
        if (wsRoot.empty()) {
            return;
        }
        const auto sockPath = core::ipc::defaultIpcEndpoint(wsRoot);
        ipcServer->start(sockPath, [&](const nlohmann::json& req) -> nlohmann::json {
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
            themeService.loadWorkspaceOverrides(ev.rootPath);
            userPrefs.recordProjectOpened(
                ev.rootPath,
                workspaceService.config().projectRoot,
                ev.projectName,
                core::project::toString(workspaceService.metadata().ecosystem));
            if (ipcServer->socketPath() != core::ipc::defaultIpcEndpoint(ev.rootPath)) {
                startWorkspaceIpc(ev.rootPath);
            }
        });
    eventBus.subscribe<core::events::LocaleChangedEvent>(
        [&](const core::events::LocaleChangedEvent& ev) {
            userPrefs.setLocale(ev.localeCode);
        });

    theme::ThemeEngine theme;
    theme.applyTheme(themeService.activeTheme());
    WindowHost windowHost;
    if (!windowHost.initialize("SynapseCode", 1380, 860, theme)) {
        std::cerr << "Failed to initialize desktop window host.\n";
        return 1;
    }

    eventBus.subscribe<core::events::ThemeChangedEvent>(
        [&](const core::events::ThemeChangedEvent& ev) {
            theme.applyTheme(themeService.activeTheme());
            userPrefs.setTheme(ev.themeId);
        });

    widgets::BoxWidgets boxes(theme);
    widgets::FolderPickerModal folderPicker(i18n, fileSystem, boxes, theme);
    auto requestFolderPicker = [&](
                                   const std::filesystem::path& startDir,
                                   const std::string& title,
                                   std::function<void(const std::filesystem::path&)> onSelected) {
        folderPicker.open(startDir, title, std::move(onSelected));
    };
    layout::ResponsiveLayout responsiveLayout;

    views::WorkbenchState state;
    state.showMainMenu = !openedInitialWorkspace;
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
        triggerBuild,
        requestFolderPicker);
    views::ActivityBarView activityBarView(i18n, boxes);
    views::CodeEditorView codeEditorView(
        i18n,
        workspaceService,
        editorService,
        reviewService,
        syntaxRegistry,
        boxes,
        theme,
        [&]() {
            gitService.refresh(workspaceService.rootPath());
        },
        &fileSystem,
        &gitService);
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
            codeEditorView.closeGitDiff();
            if (state.breakpoint == layout::Breakpoint::Compact) {
                state.compactTab = layout::CompactTab::Editor;
            }
        },
        [&]() {
            gitService.refresh(workspaceService.rootPath());
        });
    auto dirWatcher = core::filesystem::createDefaultDirectoryWatcher();
    double lastPeriodicSync = 0.0;
    views::SearchView searchView(
        i18n,
        workspaceService,
        editorService,
        toolRegistry,
        boxes,
        theme,
        [&](std::size_t line) {
            codeEditorView.closeGitDiff();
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
            codeEditorView.closeGitDiff();
            if (state.breakpoint == layout::Breakpoint::Compact) {
                state.compactTab = layout::CompactTab::Editor;
            }
        },
        [&](const std::string& relPath, const std::filesystem::path& absPath, core::git::GitFileState st) {
            state.showMainMenu = false;
            codeEditorView.openGitDiff(relPath, absPath, st);
            if (state.breakpoint == layout::Breakpoint::Compact) {
                state.compactTab = layout::CompactTab::Editor;
            }
        });
    eventBus.subscribe<core::events::GitStatusUpdatedEvent>(
        [&](const core::events::GitStatusUpdatedEvent&) {
            sourceControlView.invalidateDiffCache();
            codeEditorView.invalidateGitDiff();
        });
    views::ProjectInspectorView projectView(i18n, fileSystem, workspaceService, buildService, boxes, theme, triggerBuild);
    views::AxAssistantView axView(
        i18n,
        workspaceService,
        editorService,
        toolRegistry,
        agentProvider,
        ipcServer.get(),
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
    views::MainMenuView mainMenuView(
        i18n,
        fileSystem,
        userPrefs,
        workspaceService,
        themeService,
        pluginManager,
        boxes,
        theme,
        requestFolderPicker);

    auto gitBgProcessRunner = core::process::createDefaultProcessRunner();
    core::git::GitCliService gitBgWorker(*gitBgProcessRunner);
    std::atomic<bool> gitRefreshRunning{false};
    std::mutex gitPendingMutex;
    std::optional<core::git::GitRepoSummary> gitPendingSummary;
    std::thread gitRefreshThread;
    double lastGitSyncTime = 0.0;

    auto scheduleAsyncGitRefresh = [&](const std::filesystem::path& wsRoot) {
        if (wsRoot.empty() || gitRefreshRunning.exchange(true)) {
            return;
        }
        if (gitRefreshThread.joinable()) {
            gitRefreshThread.join();
        }
        gitRefreshThread = std::thread([&, wsRoot]() {
            auto computed = gitBgWorker.computeSummary(wsRoot);
            {
                std::lock_guard<std::mutex> lock(gitPendingMutex);
                gitPendingSummary = std::move(computed);
            }
            gitRefreshRunning.store(false);
        });
    };

    windowHost.runLoop([&]() {
        mainDispatcher.drain();
        {
            std::optional<core::git::GitRepoSummary> readySummary;
            {
                std::lock_guard<std::mutex> lock(gitPendingMutex);
                if (gitPendingSummary.has_value()) {
                    readySummary = std::move(gitPendingSummary);
                    gitPendingSummary.reset();
                }
            }
            if (readySummary.has_value()) {
                if (gitService.applySummary(std::move(*readySummary))) {
                    explorerView.invalidateCache();
                    editorService.reloadUnmodifiedOpenFiles();
                }
            }
        }
        if (explorerView.consumeWatchListDirty()) {
            dirWatcher->syncWatchedDirectories(explorerView.watchedDirectories());
        }
        const double now = ImGui::GetTime();
        const bool fsChanged = dirWatcher->pollChanges();
        if (fsChanged || (now - lastPeriodicSync) >= 2.0) {
            lastPeriodicSync = now;
            explorerView.invalidateCache();
            if (fsChanged) {
                dirWatcher->syncWatchedDirectories(explorerView.watchedDirectories());
                editorService.reloadUnmodifiedOpenFiles();
                scheduleAsyncGitRefresh(workspaceService.rootPath());
                lastGitSyncTime = now;
            }
        }
        if (!workspaceService.rootPath().empty() && (now - lastGitSyncTime) >= 2.5) {
            lastGitSyncTime = now;
            scheduleAsyncGitRefresh(workspaceService.rootPath());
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

            if (state.showMainMenu) {
                mainMenuView.render(ImVec2(0.0f, metrics.workspaceHeight), state);
            } else {
                codeEditorView.setShowMinimap(state.showMinimap);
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
            }

            statusBarView.render(
                ImVec2(0.0f, metrics.statusBarHeight),
                metrics.breakpoint,
                codeEditorView.cursorPosition(),
                state.statusBanner);
        }
        ImGui::End();

        themeSettingsView.renderModal(state.showThemeSettings);
        folderPicker.render();

        ImGui::PopStyleVar(2);
    }, &theme);

    if (gitRefreshThread.joinable()) {
        gitRefreshThread.join();
    }
    mainDispatcher.cancelAll();
    ipcServer->stop();
    return 0;
}

}
