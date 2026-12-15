#pragma once

#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <string>

namespace synapse::ui::views {

class ProjectInspectorView final : public IView {
public:
    ProjectInspectorView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void render(const ImVec2& size) override;
    void syncFromWorkspace();

private:
    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;

    bool overviewOpen_{true};
    bool targetsOpen_{true};
    bool depsOpen_{false};
    bool configOpen_{true};

    std::string activeTargetInput_;
    std::string buildTypeInput_;
    std::string buildDirInput_;
    std::string agentCliInput_;
    int tabSizeInput_{4};
    std::string syncedRoot_;
    std::string configFeedback_;
};

}
