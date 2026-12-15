#pragma once

#include "synapse/ui/theme/ThemeEngine.hpp"

#include <imgui.h>
#include <string>

namespace synapse::ui::widgets {

class BoxWidgets {
public:
    explicit BoxWidgets(const theme::ThemeEngine& theme);

    bool beginPanelBox(const char* id, const ImVec2& size, bool scrollable = true) const;
    void endPanelBox() const;

    bool beginCardBox(const char* id, const ImVec2& size = ImVec2(0.0f, 0.0f)) const;
    void endCardBox() const;

    void sectionHeader(const std::string& title, const std::string& badge = {}) const;

    bool boxButton(
        const std::string& label,
        const ImVec2& size = ImVec2(0.0f, 30.0f),
        bool primary = false,
        bool disabled = false) const;

    bool boxToggle(
        const std::string& label,
        bool active,
        const ImVec2& size = ImVec2(0.0f, 30.0f)) const;

    bool boxTile(
        const std::string& id,
        const std::string& title,
        const std::string& subtitle,
        bool selected,
        float height = 34.0f) const;

    bool boxTab(
        const std::string& id,
        const std::string& label,
        bool active,
        bool dirty,
        bool* closeRequested = nullptr) const;

    void badge(const std::string& text, const ImVec4& accentColor) const;

    void metricTile(
        const std::string& label,
        const std::string& value,
        float width = 0.0f) const;

private:
    const theme::ThemeEngine& theme_;
};

}
