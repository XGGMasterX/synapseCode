#pragma once

#include "synapse/ui/theme/ThemeEngine.hpp"

#include <imgui.h>
#include <string>

namespace synapse::ui::widgets {

enum class ActivityIcon {
    Explorer,
    Search,
    SourceControl,
    Project,
    Ax
};

enum class PaneIcon {
    LeftSidebar,
    BottomPanel,
    RightSidebar
};

class BoxWidgets {
public:
    explicit BoxWidgets(const theme::ThemeEngine& theme);

    bool beginBox(
        const char* id,
        const ImVec2& size,
        bool scrollable = false,
        ImVec2 padding = ImVec2(0.0f, 0.0f)) const;
    void endBox() const;

    bool beginSubBox(
        const char* id,
        const ImVec2& size = ImVec2(0.0f, 0.0f),
        ImVec2 padding = ImVec2(8.0f, 6.0f)) const;
    void endSubBox() const;

    void boxHeaderBar(const std::string& title, const std::string& rightMeta = {}) const;
    bool boxCollapsibleSection(const std::string& id, const std::string& title, bool& open) const;

    bool boxButton(
        const std::string& label,
        const ImVec2& size = ImVec2(0.0f, 24.0f),
        bool active = false,
        bool disabled = false) const;

    bool boxMenuButton(const std::string& label, bool active = false) const;

    bool boxActivityButton(
        const std::string& id,
        ActivityIcon icon,
        const std::string& tooltip,
        bool active) const;

    bool boxPaneToggle(
        const std::string& id,
        PaneIcon icon,
        const std::string& tooltip,
        bool active) const;

    bool boxTab(
        const std::string& id,
        const std::string& label,
        bool active,
        bool dirty,
        bool* closeRequested = nullptr,
        bool agentPending = false) const;

    bool boxTreeRow(
        const std::string& id,
        int depth,
        const std::string& label,
        const std::string& languageId,
        bool isDirectory,
        bool expanded,
        bool selected,
        const ImVec4* statusColor = nullptr,
        const std::string& statusBadge = {}) const;

    bool boxListRow(
        const std::string& id,
        const std::string& primary,
        const std::string& secondary,
        bool selected,
        const ImVec4* primaryColor = nullptr) const;

    void boxKeyValueRow(const std::string& key, const std::string& value) const;

    bool statusSegment(
        const std::string& id,
        const std::string& text,
        bool clickable = false,
        bool emphasized = false) const;

    bool verticalSplitter(const char* id, float height, float& deltaX) const;
    bool horizontalSplitter(const char* id, float width, float& deltaY) const;

private:
    ImVec4 fileIconColor(const std::string& languageId) const;

    const theme::ThemeEngine& theme_;
};

}
