#include "synapse/ui/views/StatusBarView.hpp"

namespace synapse::ui::views {

StatusBarView::StatusBarView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      boxes_(boxes),
      theme_(theme) {}

void StatusBarView::render(
    const ImVec2& size,
    layout::Breakpoint breakpoint,
    core::editor::CursorPosition cursor,
    const std::string& banner) {
    if (!boxes_.beginPanelBox("##StatusBarBox", size, false)) {
        boxes_.endPanelBox();
        return;
    }

    const auto& p = theme_.palette();
    const auto* activeDoc = editor_.activeDocument();

    boxes_.badge(
        i18n_.format("editor.cursor_label", {
            {"line", std::to_string(cursor.line)},
            {"col", std::to_string(cursor.column)},
        }),
        p.borderStrong);

    ImGui::SameLine();
    boxes_.badge(activeDoc != nullptr ? activeDoc->languageId() : "none", p.accent);

    ImGui::SameLine();
    boxes_.badge(i18n_.translate("status.encoding"), p.borderStrong);

    ImGui::SameLine();
    std::string bpKey = "status.layout_wide";
    if (breakpoint == layout::Breakpoint::Medium) {
        bpKey = "status.layout_medium";
    } else if (breakpoint == layout::Breakpoint::Compact) {
        bpKey = "status.layout_compact";
    }
    boxes_.badge(i18n_.translate(bpKey), p.borderStrong);

    ImGui::SameLine();
    boxes_.badge(workspace_.config().buildType, p.success);

    if (!banner.empty()) {
        ImGui::SameLine();
        ImGui::TextColored(p.textSecondary, "%s", banner.c_str());
    }

    boxes_.endPanelBox();
}

}
