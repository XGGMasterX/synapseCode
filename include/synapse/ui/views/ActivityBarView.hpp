#pragma once

#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/ui/views/TopBarView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

namespace synapse::ui::views {

class ActivityBarView {
public:
    ActivityBarView(
        core::i18n::ILocalizationService& i18n,
        const widgets::BoxWidgets& boxes);

    void render(const ImVec2& size, WorkbenchState& state);

private:
    core::i18n::ILocalizationService& i18n_;
    const widgets::BoxWidgets& boxes_;
};

}
