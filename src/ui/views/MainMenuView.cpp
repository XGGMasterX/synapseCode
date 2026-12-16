#include "synapse/ui/views/MainMenuView.hpp"
#include "synapse/core/platform/PlatformUtils.hpp"
#include "synapse/core/project/ProjectScaffolderService.hpp"

#include <algorithm>
#include <cctype>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

namespace {

std::string toLowerAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

}

MainMenuView::MainMenuView(
    core::i18n::ILocalizationService& i18n,
    const core::filesystem::IFileSystem& fileSystem,
    core::config::UserPreferencesService& preferences,
    core::project::WorkspaceService& workspace,
    core::theme::IThemeService& themeService,
    core::plugins::PluginManager& pluginManager,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    widgets::FolderPickerRequestFn onBrowseFolder)
    : i18n_(i18n),
      fileSystem_(fileSystem),
      preferences_(preferences),
      workspace_(workspace),
      themeService_(themeService),
      pluginManager_(pluginManager),
      boxes_(boxes),
      theme_(theme),
      onBrowseFolder_(std::move(onBrowseFolder)) {
    const auto home = core::platform::homeDirectory();
    if (!home.empty()) {
        newProjectDir_ = home.generic_string();
    }
}

void MainMenuView::render(const ImVec2& size, WorkbenchState& state) {
    if (!boxes_.beginBox("##MainMenuBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const auto& p = theme_.palette();
    boxes_.boxHeaderBar(i18n_.translate("main_menu.title"), i18n_.translate("main_menu.subtitle"));

    const float totalW = std::max(ImGui::GetContentRegionAvail().x, 320.0f);
    const float totalH = std::max(ImGui::GetContentRegionAvail().y, 200.0f);
    const float navW = std::clamp(totalW * 0.22f, 175.0f, 230.0f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 10.0f));
    ImGui::BeginChild("##MainMenuNav", ImVec2(navW, totalH), ImGuiChildFlags_None);
    {
        if (boxes_.boxButton(
                i18n_.translate("main_menu.tab_projects") + "##MMProjects",
                ImVec2(-1.0f, 28.0f),
                activeSection_ == Section::Projects)) {
            activeSection_ = Section::Projects;
            feedback_.clear();
        }
        ImGui::Spacing();
        if (boxes_.boxButton(
                i18n_.translate("main_menu.tab_new_project") + "##MMNewProj",
                ImVec2(-1.0f, 28.0f),
                activeSection_ == Section::NewProject)) {
            activeSection_ = Section::NewProject;
            feedback_.clear();
        }
        ImGui::Spacing();
        if (boxes_.boxButton(
                i18n_.translate("main_menu.tab_settings") + "##MMSettings",
                ImVec2(-1.0f, 28.0f),
                activeSection_ == Section::Settings)) {
            activeSection_ = Section::Settings;
            settingsSynced_ = false;
            feedback_.clear();
        }

        if (!workspace_.rootPath().empty()) {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            if (boxes_.boxButton(
                    i18n_.translate("main_menu.back_to_editor") + "##MMBack",
                    ImVec2(-1.0f, 28.0f),
                    false)) {
                state.showMainMenu = false;
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::SameLine(0.0f, 0.0f);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 divPos = ImGui::GetCursorScreenPos();
    draw->AddLine(
        ImVec2(divPos.x, divPos.y),
        ImVec2(divPos.x, divPos.y + totalH),
        ImGui::GetColorU32(p.borderSubtle));
    ImGui::Dummy(ImVec2(1.0f, totalH));
    ImGui::SameLine(0.0f, 0.0f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
    if (ImGui::BeginChild("##MainMenuContent", ImVec2(0.0f, totalH), ImGuiChildFlags_None)) {
        switch (activeSection_) {
            case Section::Projects:
                renderProjectsSection(state);
                break;
            case Section::NewProject:
                renderNewProjectSection(state);
                break;
            case Section::Settings:
                renderSettingsSection(state);
                break;
        }
        if (!feedback_.empty()) {
            ImGui::Spacing();
            ImGui::TextColored(feedbackOk_ ? p.gitCreated : p.gitDeleted, "%s", feedback_.c_str());
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    boxes_.endBox();
}

void MainMenuView::renderProjectsSection(WorkbenchState& state) {
    const auto& p = theme_.palette();

    ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("main_menu.open_folder_section").c_str());
    ImGui::Spacing();
    if (boxes_.beginSubBox("##MMOpenFolderBox")) {
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("topbar.workspace_root_label").c_str());
        const float browseW = onBrowseFolder_ ? 94.0f : 0.0f;
        ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - browseW - (onBrowseFolder_ ? 6.0f : 0.0f), 140.0f));
        const std::string wsHint = i18n_.translate("topbar.workspace_path_placeholder");
        bool submitOpen = ImGui::InputTextWithHint(
            "##MMOpenWsInput",
            wsHint.c_str(),
            &openWsPath_,
            ImGuiInputTextFlags_EnterReturnsTrue);
        if (onBrowseFolder_) {
            ImGui::SameLine(0.0f, 6.0f);
            if (boxes_.boxButton(i18n_.translate("picker.browse") + "##MMBrowseWs", ImVec2(browseW, 22.0f))) {
                onBrowseFolder_(
                    openWsPath_,
                    i18n_.translate("topbar.workspace_root_label"),
                    [this](const std::filesystem::path& picked) {
                        openWsPath_ = picked.generic_string();
                    });
            }
        }

        ImGui::Spacing();
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("topbar.config_root_label").c_str());
        ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - browseW - (onBrowseFolder_ ? 6.0f : 0.0f), 140.0f));
        const std::string cfgHint = i18n_.translate("topbar.config_root_placeholder");
        if (ImGui::InputTextWithHint(
                "##MMOpenCfgInput",
                cfgHint.c_str(),
                &openProjectRoot_,
                ImGuiInputTextFlags_EnterReturnsTrue)) {
            submitOpen = true;
        }
        if (onBrowseFolder_) {
            ImGui::SameLine(0.0f, 6.0f);
            if (boxes_.boxButton(i18n_.translate("picker.browse") + "##MMBrowseCfg", ImVec2(browseW, 22.0f))) {
                std::filesystem::path start = openWsPath_;
                if (!openProjectRoot_.empty()) {
                    const std::filesystem::path cfgP(openProjectRoot_);
                    start = cfgP.is_absolute() ? cfgP : (std::filesystem::path(openWsPath_) / cfgP);
                }
                onBrowseFolder_(
                    start,
                    i18n_.translate("topbar.config_root_label"),
                    [this](const std::filesystem::path& picked) {
                        std::error_code ec;
                        const auto rel = std::filesystem::relative(picked, openWsPath_, ec);
                        if (!ec && !rel.empty() && rel.generic_string().rfind("..", 0) != 0) {
                            openProjectRoot_ = rel.generic_string();
                        } else {
                            openProjectRoot_ = picked.generic_string();
                        }
                    });
            }
        }

        ImGui::Spacing();
        if (boxes_.boxButton(
                i18n_.translate("main_menu.open") + "##MMOpenBtn",
                ImVec2(120.0f, 26.0f),
                true,
                openWsPath_.empty())) {
            submitOpen = true;
        }

        if (submitOpen && !openWsPath_.empty()) {
            if (workspace_.openWorkspace(openWsPath_, openProjectRoot_)) {
                state.statusBanner = i18n_.translate("status.workspace_ready");
                state.showMainMenu = false;
                feedback_.clear();
            } else {
                feedbackOk_ = false;
                feedback_ = i18n_.translate("explorer.empty");
            }
        }
    }
    boxes_.endSubBox();

    ImGui::Spacing();
    ImGui::Spacing();
    ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("main_menu.recent_projects").c_str());
    ImGui::Spacing();

    const std::string filterHint = i18n_.translate("main_menu.filter_recent");
    ImGui::SetNextItemWidth(std::min(ImGui::GetContentRegionAvail().x, 360.0f));
    ImGui::InputTextWithHint("##MMRecentFilter", filterHint.c_str(), &recentFilter_);
    ImGui::Spacing();

    const auto recentCopy = preferences_.preferences().recentProjects;
    const std::string needle = toLowerAscii(recentFilter_);
    const std::string activeWs = workspace_.rootPath().generic_string();

    if (recentCopy.empty()) {
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("main_menu.no_recent").c_str());
        return;
    }

    for (std::size_t i = 0; i < recentCopy.size(); ++i) {
        const auto& item = recentCopy[i];
        if (!needle.empty() &&
            toLowerAscii(item.name).find(needle) == std::string::npos &&
            toLowerAscii(item.path).find(needle) == std::string::npos) {
            continue;
        }

        const bool existsOnDisk = fileSystem_.isDirectory(item.path);
        const bool isActive = (!activeWs.empty() && item.path == activeWs);

        if (boxes_.beginSubBox(("##MMRecentRow_" + std::to_string(i)).c_str())) {
            ImGui::TextColored(p.textPrimary, "%s", item.name.c_str());
            if (!item.ecosystem.empty()) {
                ImGui::SameLine(0.0f, 8.0f);
                ImGui::TextColored(p.textMuted, "[%s]", item.ecosystem.c_str());
            }
            if (isActive) {
                ImGui::SameLine(0.0f, 8.0f);
                ImGui::TextColored(p.gitCreated, "%s", i18n_.translate("main_menu.active_badge").c_str());
            } else if (!existsOnDisk) {
                ImGui::SameLine(0.0f, 8.0f);
                ImGui::TextColored(p.gitDeleted, "%s", i18n_.translate("main_menu.missing_badge").c_str());
            }

            ImGui::TextColored(p.textMuted, "%s", item.path.c_str());
            if (!item.projectRoot.empty()) {
                ImGui::SameLine(0.0f, 8.0f);
                ImGui::TextColored(p.textSecondary, "(%s)", item.projectRoot.c_str());
            }

            ImGui::Spacing();
            if (boxes_.boxButton(
                    i18n_.translate("main_menu.open") + "##MMRecOpen_" + std::to_string(i),
                    ImVec2(88.0f, 24.0f),
                    true,
                    !existsOnDisk)) {
                if (workspace_.openWorkspace(item.path, item.projectRoot)) {
                    state.statusBanner = i18n_.translate("status.workspace_ready");
                    state.showMainMenu = false;
                }
            }
            ImGui::SameLine(0.0f, 6.0f);
            if (boxes_.boxButton(
                    i18n_.translate("main_menu.remove") + "##MMRecDel_" + std::to_string(i),
                    ImVec2(88.0f, 24.0f),
                    false)) {
                preferences_.removeRecentProject(item.path);
            }
        }
        boxes_.endSubBox();
        ImGui::Spacing();
    }
}

void MainMenuView::renderNewProjectSection(WorkbenchState& state) {
    const auto& p = theme_.palette();
    ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("main_menu.new_project_section").c_str());
    ImGui::Spacing();

    if (boxes_.beginSubBox("##MMNewProjBox")) {
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("main_menu.project_name").c_str());
        ImGui::SetNextItemWidth(340.0f);
        ImGui::InputTextWithHint("##MMNewName", "MyApp", &newProjectName_);

        ImGui::Spacing();
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("main_menu.project_dir").c_str());
        const float browseW = onBrowseFolder_ ? 94.0f : 0.0f;
        ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - browseW - (onBrowseFolder_ ? 6.0f : 0.0f), 140.0f));
        ImGui::InputText("##MMNewDir", &newProjectDir_);
        if (onBrowseFolder_) {
            ImGui::SameLine(0.0f, 6.0f);
            if (boxes_.boxButton(i18n_.translate("picker.browse") + "##MMBrowseNewDir", ImVec2(browseW, 22.0f))) {
                onBrowseFolder_(
                    newProjectDir_,
                    i18n_.translate("main_menu.project_dir"),
                    [this](const std::filesystem::path& picked) {
                        newProjectDir_ = picked.generic_string();
                    });
            }
        }

        ImGui::Spacing();
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("main_menu.build_system").c_str());
        const char* types[] = {"C++ (CMake)", "Kotlin / Java (Gradle)"};
        ImGui::SetNextItemWidth(260.0f);
        ImGui::Combo("##MMNewType", &newProjectType_, types, 2);

        ImGui::Spacing();
        const bool disabled = newProjectName_.empty() || newProjectDir_.empty();
        if (boxes_.boxButton(
                i18n_.translate("main_menu.create_and_open") + "##MMCreateBtn",
                ImVec2(160.0f, 26.0f),
                true,
                disabled)) {
            const std::filesystem::path targetDir = std::filesystem::path(newProjectDir_) / newProjectName_;
            if (!fileSystem_.createDirectories(targetDir)) {
                feedbackOk_ = false;
                feedback_ = i18n_.translate("main_menu.create_error");
            } else {
                core::project::ProjectScaffolderService scaffolder(fileSystem_);
                core::project::ScaffoldResult res;
                if (newProjectType_ == 0) {
                    core::project::WorkspaceConfig cfg;
                    cfg.executableName = newProjectName_;
                    res = scaffolder.syncOrCreateCMake(targetDir, newProjectName_, cfg, 20);
                } else {
                    res = scaffolder.createGradleKotlin(targetDir, newProjectName_, 21);
                }

                if (res.ok && workspace_.openWorkspace(targetDir)) {
                    feedbackOk_ = true;
                    feedback_ = i18n_.translate("main_menu.created_ok");
                    state.statusBanner = feedback_;
                    state.showMainMenu = false;
                } else {
                    feedbackOk_ = false;
                    feedback_ = res.message.empty() ? i18n_.translate("main_menu.create_error") : res.message;
                }
            }
        }
    }
    boxes_.endSubBox();
}

void MainMenuView::renderSettingsSection(WorkbenchState& state) {
    const auto& p = theme_.palette();
    const auto& prefs = preferences_.preferences();
    if (!settingsSynced_) {
        agentCliBuf_ = prefs.defaultAgentCliCommand;
        settingsSynced_ = true;
    }

    ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("main_menu.settings_section").c_str());
    ImGui::Spacing();

    if (boxes_.beginSubBox("##MMSettingsBox")) {
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("main_menu.language_label").c_str());
        const auto locales = i18n_.availableLocales();
        std::string activeLocaleName = i18n_.activeLocale();
        for (const auto& loc : locales) {
            if (loc.code == i18n_.activeLocale()) {
                activeLocaleName = loc.displayName + " (" + loc.code + ")";
                break;
            }
        }
        ImGui::SetNextItemWidth(260.0f);
        if (ImGui::BeginCombo("##MMLocaleCombo", activeLocaleName.c_str())) {
            for (const auto& loc : locales) {
                const bool selected = (loc.code == i18n_.activeLocale());
                const std::string label = loc.displayName + " (" + loc.code + ")";
                if (ImGui::Selectable(label.c_str(), selected)) {
                    i18n_.setLocale(loc.code);
                    preferences_.setLocale(loc.code);
                    if (!workspace_.rootPath().empty()) {
                        workspace_.updateConfig("locale", loc.code);
                    }
                    feedbackOk_ = true;
                    feedback_ = i18n_.translate("main_menu.settings_saved");
                }
                if (selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }

        ImGui::Spacing();
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("main_menu.theme_label").c_str());
        const auto themes = themeService_.availableThemes();
        const std::string activeThemeId = themeService_.activeThemeId();
        std::string activeThemeName = activeThemeId;
        for (const auto& t : themes) {
            if (t.id == activeThemeId) {
                activeThemeName = t.name;
                break;
            }
        }
        ImGui::SetNextItemWidth(260.0f);
        if (ImGui::BeginCombo("##MMThemeCombo", activeThemeName.c_str())) {
            for (const auto& t : themes) {
                const bool selected = (t.id == activeThemeId);
                if (ImGui::Selectable(t.name.c_str(), selected)) {
                    themeService_.setTheme(t.id);
                    preferences_.setTheme(t.id);
                    if (!workspace_.rootPath().empty()) {
                        workspace_.updateConfig("theme", t.id);
                    }
                    feedbackOk_ = true;
                    feedback_ = i18n_.translate("main_menu.settings_saved");
                }
                if (selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine(0.0f, 8.0f);
        if (boxes_.boxButton(i18n_.translate("main_menu.customize_colors") + "##MMOpenThemeModal", ImVec2(0.0f, 22.0f))) {
            state.showThemeSettings = true;
        }

        ImGui::Spacing();
        bool reopen = prefs.reopenLastProject;
        if (ImGui::Checkbox(i18n_.translate("main_menu.reopen_last").c_str(), &reopen)) {
            preferences_.setReopenLastProject(reopen);
            feedbackOk_ = true;
            feedback_ = i18n_.translate("main_menu.settings_saved");
        }

        ImGui::Spacing();
        int tabSize = prefs.defaultTabSize;
        ImGui::SetNextItemWidth(140.0f);
        if (ImGui::InputInt(i18n_.translate("main_menu.default_tab_size").c_str(), &tabSize)) {
            tabSize = std::clamp(tabSize, 2, 8);
            preferences_.setDefaultTabSize(tabSize);
        }

        int jobs = prefs.defaultParallelJobs;
        ImGui::SetNextItemWidth(140.0f);
        if (ImGui::InputInt(i18n_.translate("main_menu.default_jobs").c_str(), &jobs)) {
            jobs = std::clamp(jobs, 1, 32);
            preferences_.setDefaultParallelJobs(jobs);
        }

        ImGui::Spacing();
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("main_menu.default_agent_cli").c_str());
        ImGui::SetNextItemWidth(std::min(ImGui::GetContentRegionAvail().x - 100.0f, 400.0f));
        if (ImGui::InputText("##MMAgentCli", &agentCliBuf_, ImGuiInputTextFlags_EnterReturnsTrue)) {
            preferences_.setDefaultAgentCliCommand(agentCliBuf_);
            feedbackOk_ = true;
            feedback_ = i18n_.translate("main_menu.settings_saved");
        }
        ImGui::SameLine(0.0f, 6.0f);
        if (boxes_.boxButton(i18n_.translate("project.apply_config") + "##MMSaveCli", ImVec2(92.0f, 22.0f), true)) {
            preferences_.setDefaultAgentCliCommand(agentCliBuf_);
            feedbackOk_ = true;
            feedback_ = i18n_.translate("main_menu.settings_saved");
        }
    }
    boxes_.endSubBox();

    ImGui::Spacing();
    ImGui::Spacing();
    ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("main_menu.plugins_section").c_str());
    ImGui::Spacing();
    if (boxes_.beginSubBox("##MMPluginsBox")) {
        const auto plugins = pluginManager_.loadedPlugins();
        if (plugins.empty()) {
            ImGui::TextColored(p.textMuted, "%s", i18n_.translate("plugins.none").c_str());
        } else {
            for (const auto& plug : plugins) {
                boxes_.boxKeyValueRow(plug.name, plug.version);
            }
        }
        ImGui::Spacing();
        if (boxes_.boxButton(i18n_.translate("plugins.reload") + "##MMReloadPlugs", ImVec2(140.0f, 24.0f))) {
            pluginManager_.unloadAll();
            const auto loaded = pluginManager_.discoverAndLoad(
                core::plugins::PluginManager::defaultSearchDirectories(workspace_.rootPath()));
            feedbackOk_ = true;
            feedback_ = i18n_.format("plugins.loaded_count", {{"count", std::to_string(loaded)}});
        }
    }
    boxes_.endSubBox();
}

}
