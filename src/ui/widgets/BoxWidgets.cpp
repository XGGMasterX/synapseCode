#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <algorithm>

namespace synapse::ui::widgets {

BoxWidgets::BoxWidgets(const theme::ThemeEngine& theme)
    : theme_(theme) {}

bool BoxWidgets::beginPanelBox(const char* id, const ImVec2& size, bool scrollable) const {
    const auto& p = theme_.palette();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.panelBg);
    ImGui::PushStyleColor(ImGuiCol_Border, p.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 10.0f));
    ImGuiWindowFlags flags = scrollable ? ImGuiWindowFlags_None
                                        : (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    return ImGui::BeginChild(id, size, ImGuiChildFlags_Borders, flags);
}

void BoxWidgets::endPanelBox() const {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

bool BoxWidgets::beginCardBox(const char* id, const ImVec2& size) const {
    const auto& p = theme_.palette();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, p.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 5.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
    ImGuiChildFlags childFlags = ImGuiChildFlags_Borders;
    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_None;
    if (size.y <= 0.0f) {
        childFlags |= ImGuiChildFlags_AutoResizeY;
        windowFlags |= ImGuiWindowFlags_NoScrollbar;
    }
    return ImGui::BeginChild(id, size, childFlags, windowFlags);
}

void BoxWidgets::endCardBox() const {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

void BoxWidgets::sectionHeader(const std::string& title, const std::string& badgeText) const {
    const auto& p = theme_.palette();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float availW = ImGui::GetContentRegionAvail().x;
    const float height = 28.0f;

    draw->AddRectFilled(
        pos,
        ImVec2(pos.x + availW, pos.y + height),
        ImGui::GetColorU32(p.cardBg),
        4.0f);
    draw->AddRect(
        pos,
        ImVec2(pos.x + availW, pos.y + height),
        ImGui::GetColorU32(p.borderSubtle),
        4.0f);
    draw->AddRectFilled(
        ImVec2(pos.x + 1.0f, pos.y + 4.0f),
        ImVec2(pos.x + 4.0f, pos.y + height - 4.0f),
        ImGui::GetColorU32(p.accent),
        2.0f);

    const ImVec2 textPos(pos.x + 11.0f, pos.y + (height - ImGui::GetTextLineHeight()) * 0.5f);
    draw->AddText(textPos, ImGui::GetColorU32(p.textPrimary), title.c_str());

    if (!badgeText.empty()) {
        const ImVec2 badgeTextSize = ImGui::CalcTextSize(badgeText.c_str());
        const float bw = badgeTextSize.x + 12.0f;
        const float bh = 18.0f;
        const ImVec2 bMin(pos.x + availW - bw - 6.0f, pos.y + (height - bh) * 0.5f);
        const ImVec2 bMax(bMin.x + bw, bMin.y + bh);
        draw->AddRectFilled(bMin, bMax, ImGui::GetColorU32(p.accentSoft), 3.0f);
        draw->AddRect(bMin, bMax, ImGui::GetColorU32(p.accent), 3.0f);
        draw->AddText(
            ImVec2(bMin.x + 6.0f, bMin.y + (bh - badgeTextSize.y) * 0.5f),
            ImGui::GetColorU32(p.textPrimary),
            badgeText.c_str());
    }

    ImGui::Dummy(ImVec2(availW, height + 2.0f));
}

bool BoxWidgets::boxButton(
    const std::string& label,
    const ImVec2& size,
    bool primary,
    bool disabled) const {
    const auto& p = theme_.palette();
    ImGui::BeginDisabled(disabled);

    if (primary) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.25f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.40f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.55f));
        ImGui::PushStyleColor(ImGuiCol_Border, p.accent);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, p.cardBg);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, p.cardHoverBg);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, p.cardActiveBg);
        ImGui::PushStyleColor(ImGuiCol_Border, p.borderStrong);
    }
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);

    ImVec2 effectiveSize = size;
    if (effectiveSize.x == 0.0f) {
        effectiveSize.x = ImGui::CalcTextSize(label.c_str(), nullptr, true).x + 22.0f;
    }

    const bool clicked = ImGui::Button(label.c_str(), effectiveSize);

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(4);
    ImGui::EndDisabled();
    return clicked;
}

bool BoxWidgets::boxToggle(
    const std::string& label,
    bool active,
    const ImVec2& size) const {
    return boxButton(label, size, active, false);
}

bool BoxWidgets::boxTile(
    const std::string& id,
    const std::string& title,
    const std::string& subtitle,
    bool selected,
    float height) const {
    const auto& p = theme_.palette();
    const float availW = ImGui::GetContentRegionAvail().x;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 tileSize(std::max(availW, 40.0f), height);

    const bool clicked = ImGui::InvisibleButton(id.c_str(), tileSize);
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImVec4 bg = p.cardBg;
    ImVec4 border = p.borderSubtle;
    if (selected) {
        bg = p.cardActiveBg;
        border = p.accent;
    } else if (hovered) {
        bg = p.cardHoverBg;
        border = p.borderStrong;
    }

    const ImVec2 maxPos(pos.x + tileSize.x, pos.y + tileSize.y);
    draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(bg), 5.0f);
    draw->AddRect(pos, maxPos, ImGui::GetColorU32(border), 5.0f);

    if (selected) {
        draw->AddRectFilled(
            ImVec2(pos.x + 1.0f, pos.y + 4.0f),
            ImVec2(pos.x + 4.0f, maxPos.y - 4.0f),
            ImGui::GetColorU32(p.accent),
            2.0f);
    }

    const float textX = pos.x + 11.0f;
    if (subtitle.empty()) {
        const float textY = pos.y + (height - ImGui::GetTextLineHeight()) * 0.5f;
        draw->AddText(ImVec2(textX, textY), ImGui::GetColorU32(p.textPrimary), title.c_str());
    } else {
        draw->AddText(ImVec2(textX, pos.y + 4.0f), ImGui::GetColorU32(p.textPrimary), title.c_str());
        draw->AddText(
            ImVec2(textX, pos.y + 4.0f + ImGui::GetTextLineHeight()),
            ImGui::GetColorU32(p.textSecondary),
            subtitle.c_str());
    }

    return clicked;
}

bool BoxWidgets::boxTab(
    const std::string& id,
    const std::string& label,
    bool active,
    bool dirty,
    bool* closeRequested) const {
    const auto& p = theme_.palette();
    const ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
    const float closeAreaW = closeRequested != nullptr ? 22.0f : 0.0f;
    const float dirtyW = dirty ? 10.0f : 0.0f;
    const float tabW = textSize.x + 22.0f + closeAreaW + dirtyW;
    const float tabH = 28.0f;

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(id.c_str(), ImVec2(tabW, tabH));
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + tabW, pos.y + tabH);
    const ImVec4 bg = active ? p.cardActiveBg : (hovered ? p.cardHoverBg : p.cardBg);
    const ImVec4 border = active ? p.accent : p.borderSubtle;

    draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(bg), 5.0f);
    draw->AddRect(pos, maxPos, ImGui::GetColorU32(border), 5.0f);

    if (active) {
        draw->AddRectFilled(
            ImVec2(pos.x + 4.0f, maxPos.y - 3.0f),
            ImVec2(maxPos.x - 4.0f, maxPos.y - 1.0f),
            ImGui::GetColorU32(p.accent),
            1.0f);
    }

    float cursorX = pos.x + 10.0f;
    if (dirty) {
        draw->AddCircleFilled(
            ImVec2(cursorX + 3.0f, pos.y + tabH * 0.5f),
            3.5f,
            ImGui::GetColorU32(p.warning));
        cursorX += 10.0f;
    }

    draw->AddText(
        ImVec2(cursorX, pos.y + (tabH - textSize.y) * 0.5f),
        ImGui::GetColorU32(active ? p.textPrimary : p.textSecondary),
        label.c_str());

    if (closeRequested != nullptr) {
        const ImVec2 closeMin(maxPos.x - 20.0f, pos.y + 5.0f);
        const ImVec2 closeMax(maxPos.x - 4.0f, maxPos.y - 5.0f);
        const ImVec2 mouse = ImGui::GetMousePos();
        const bool overClose =
            mouse.x >= closeMin.x && mouse.x <= closeMax.x &&
            mouse.y >= closeMin.y && mouse.y <= closeMax.y;
        if (overClose) {
            draw->AddRectFilled(closeMin, closeMax, ImGui::GetColorU32(p.danger), 3.0f);
        }
        draw->AddText(
            ImVec2(closeMin.x + 4.0f, pos.y + (tabH - textSize.y) * 0.5f - 1.0f),
            ImGui::GetColorU32(overClose ? p.textPrimary : p.textMuted),
            "x");
        if (clicked && overClose) {
            *closeRequested = true;
            return false;
        }
    }

    return clicked;
}

void BoxWidgets::badge(const std::string& text, const ImVec4& accentColor) const {
    const ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
    const float w = textSize.x + 14.0f;
    const float h = 22.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 maxPos(pos.x + w, pos.y + h);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec4 fill(accentColor.x, accentColor.y, accentColor.z, 0.18f);
    draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(fill), 4.0f);
    draw->AddRect(pos, maxPos, ImGui::GetColorU32(accentColor), 4.0f);
    draw->AddText(
        ImVec2(pos.x + 7.0f, pos.y + (h - textSize.y) * 0.5f),
        ImGui::GetColorU32(theme_.palette().textPrimary),
        text.c_str());
    ImGui::Dummy(ImVec2(w, h));
}

void BoxWidgets::metricTile(
    const std::string& label,
    const std::string& value,
    float width) const {
    const auto& p = theme_.palette();
    const float tileW = width > 0.0f ? width : ImGui::GetContentRegionAvail().x;
    const float tileH = 48.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 maxPos(pos.x + tileW, pos.y + tileH);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(p.cardBg), 5.0f);
    draw->AddRect(pos, maxPos, ImGui::GetColorU32(p.borderSubtle), 5.0f);

    draw->AddText(
        ImVec2(pos.x + 10.0f, pos.y + 6.0f),
        ImGui::GetColorU32(p.textMuted),
        label.c_str());
    draw->AddText(
        ImVec2(pos.x + 10.0f, pos.y + 24.0f),
        ImGui::GetColorU32(p.textPrimary),
        value.c_str());

    ImGui::Dummy(ImVec2(tileW, tileH));
}

}
