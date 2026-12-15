#pragma once

#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/theme/IThemeService.hpp"
#include "synapse/ui/theme/ThemeEngine.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <string>

namespace synapse::ui::views {

class ThemeSettingsView {
public:
    ThemeSettingsView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::theme::IThemeService& themeService,
        theme::ThemeEngine& themeEngine,
        const widgets::BoxWidgets& boxes);

    void renderModal(bool& open);

private:
    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::theme::IThemeService& themeService_;
    theme::ThemeEngine& themeEngine_;
    const widgets::BoxWidgets& boxes_;
    int activeCategory_{0};
};

}
