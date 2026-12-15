#include "synapse/ui/views/ThemeSettingsView.hpp"

#include <array>
#include <string>

namespace synapse::ui::views {

ThemeSettingsView::ThemeSettingsView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::theme::IThemeService& themeService,
    theme::ThemeEngine& themeEngine,
    const widgets::BoxWidgets& boxes)
    : i18n_(i18n),
      workspace_(workspace),
      themeService_(themeService),
      themeEngine_(themeEngine),
      boxes_(boxes) {}

void ThemeSettingsView::renderModal(bool& open) {
    if (!open) {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(520.0f, 460.0f), ImGuiCond_FirstUseEver);
    const std::string title = i18n_.translate("theme.title") + "###ThemeSettingsWin";
    if (!ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        return;
    }

    const auto& p = themeEngine_.palette();
    ImGui::TextColored(p.textMuted, "%s", i18n_.translate("theme.presets").c_str());

    const auto themes = themeService_.availableThemes();
    const std::string activeId = themeService_.activeThemeId();
    for (std::size_t i = 0; i < themes.size(); ++i) {
        const bool selected = (themes[i].id == activeId);
        if (boxes_.boxButton(themes[i].name + "##Thm_" + themes[i].id, ImVec2(0.0f, 26.0f), selected)) {
            if (themeService_.setTheme(themes[i].id)) {
                workspace_.updateConfig("theme", themes[i].id);
                themeEngine_.applyTheme(themeService_.activeTheme());
            }
        }
        if (i + 1 < themes.size()) {
            ImGui::SameLine(0.0f, 6.0f);
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    const std::array<std::pair<const char*, const char*>, 4> categories{{
        {"ui.", "UI"},
        {"editor.", "Editor"},
        {"status.", "Status"},
        {"syntax.", "Syntax"},
    }};

    for (int i = 0; i < 4; ++i) {
        if (boxes_.boxButton(
                std::string(categories[static_cast<std::size_t>(i)].second) + "##ThmCat_" + std::to_string(i),
                ImVec2(0.0f, 24.0f),
                activeCategory_ == i)) {
            activeCategory_ = i;
        }
        if (i < 3) {
            ImGui::SameLine(0.0f, 4.0f);
        }
    }
    ImGui::SameLine();
    if (boxes_.boxButton(i18n_.translate("theme.reset") + "##ThmReset", ImVec2(0.0f, 24.0f), false)) {
        themeService_.resetOverrides();
        themeEngine_.applyTheme(themeService_.activeTheme());
    }

    ImGui::Spacing();
    const auto activeDef = themeService_.activeTheme();
    const std::string prefix = categories[static_cast<std::size_t>(activeCategory_)].first;

    if (boxes_.beginBox("##ThemeColorsScroll", ImVec2(0.0f, 0.0f), true, ImVec2(8.0f, 8.0f))) {
        for (const auto& [key, rgba] : activeDef.colors) {
            if (key.rfind(prefix, 0) != 0) {
                continue;
            }
            float col[4] = {rgba.r, rgba.g, rgba.b, rgba.a};
            ImGui::TextColored(p.textSecondary, "%-24s", key.c_str());
            ImGui::SameLine();
            ImGui::SetNextItemWidth(200.0f);
            if (ImGui::ColorEdit4(
                    ("##col_" + key).c_str(),
                    col,
                    ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar)) {
                core::theme::ColorRgba updated{col[0], col[1], col[2], col[3]};
                themeService_.setColorOverride(key, updated.toHex(updated.a < 0.996f));
                themeEngine_.applyTheme(themeService_.activeTheme());
            }
            ImGui::SameLine();
            ImGui::TextColored(p.textMuted, "%s", rgba.toHex().c_str());
        }
    }
    boxes_.endBox();

    ImGui::End();
}

}
