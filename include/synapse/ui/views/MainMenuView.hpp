#pragma once

#include "synapse/core/config/UserPreferencesService.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/plugins/PluginManager.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/theme/IThemeService.hpp"
#include "synapse/ui/views/TopBarView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"
#include "synapse/ui/widgets/FolderPickerModal.hpp"

#include <string>

namespace synapse::ui::views {

class MainMenuView {
public:
    MainMenuView(
        core::i18n::ILocalizationService& i18n,
        const core::filesystem::IFileSystem& fileSystem,
        core::config::UserPreferencesService& preferences,
        core::project::WorkspaceService& workspace,
        core::theme::IThemeService& themeService,
        core::plugins::PluginManager& pluginManager,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme,
        widgets::FolderPickerRequestFn onBrowseFolder = {});

    void render(const ImVec2& size, WorkbenchState& state);

private:
    enum class Section {
        Projects,
        NewProject,
        Settings,
    };

    void renderProjectsSection(WorkbenchState& state);
    void renderNewProjectSection(WorkbenchState& state);
    void renderSettingsSection(WorkbenchState& state);

    core::i18n::ILocalizationService& i18n_;
    const core::filesystem::IFileSystem& fileSystem_;
    core::config::UserPreferencesService& preferences_;
    core::project::WorkspaceService& workspace_;
    core::theme::IThemeService& themeService_;
    core::plugins::PluginManager& pluginManager_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    widgets::FolderPickerRequestFn onBrowseFolder_;

    Section activeSection_{Section::Projects};
    std::string recentFilter_;
    std::string openWsPath_;
    std::string openProjectRoot_;

    std::string newProjectName_;
    std::string newProjectDir_;
    int newProjectType_{0};

    std::string agentCliBuf_;
    bool settingsSynced_{false};
    std::string feedback_;
    bool feedbackOk_{true};
};

}
