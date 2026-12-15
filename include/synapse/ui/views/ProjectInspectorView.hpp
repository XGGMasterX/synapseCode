#pragma once

#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/ProjectScaffolderService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <functional>
#include <string>

namespace synapse::ui::views {

class ProjectInspectorView final : public IView {
public:
    ProjectInspectorView(
        core::i18n::ILocalizationService& i18n,
        const core::filesystem::IFileSystem& fileSystem,
        core::project::WorkspaceService& workspace,
        core::build::AsyncBuildService& buildService,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme,
        std::function<void(core::build::BuildAction)> onBuildRequested = {});

    void render(const ImVec2& size) override;
    void syncFromWorkspace();

private:
    core::i18n::ILocalizationService& i18n_;
    core::project::ProjectScaffolderService scaffolder_;
    core::project::WorkspaceService& workspace_;
    core::build::AsyncBuildService& buildService_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::function<void(core::build::BuildAction)> onBuildRequested_;

    bool overviewOpen_{true};
    bool toolchainOpen_{true};
    bool targetsOpen_{true};
    bool depsOpen_{false};
    bool configOpen_{true};

    core::build::ToolchainInfo detectedToolchain_;
    std::string activeTargetInput_;
    std::string buildTypeInput_;
    std::string buildDirInput_;
    std::string exeNameInput_;
    std::string exePathInput_;
    std::string runWorkDirInput_;
    std::string configureArgsInput_;
    std::string compilerInput_;
    std::string generatorInput_;
    std::string presetInput_;
    std::string jdkPathInput_;
    int maxJobsInput_{4};
    std::string runArgsInput_;
    std::string agentCliInput_;
    int tabSizeInput_{4};
    std::string syncedRoot_;
    std::string configFeedback_;
};

}
