#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <algorithm>
#include <cmath>

namespace synapse::ui::widgets {

namespace {

std::string truncateTextToWidth(const std::string& text, float maxWidth, bool* truncated = nullptr) {
    if (truncated != nullptr) {
        *truncated = false;
    }
    if (text.empty() || maxWidth <= 0.0f) {
        if (truncated != nullptr && !text.empty()) {
            *truncated = true;
        }
        return {};
    }
    if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth) {
        return text;
    }
    if (truncated != nullptr) {
        *truncated = true;
    }
    const std::string ellipsis = "...";
    const float ellipsisW = ImGui::CalcTextSize(ellipsis.c_str()).x;
    if (ellipsisW >= maxWidth) {
        return {};
    }
    std::size_t low = 0;
    std::size_t high = text.size();
    while (low < high) {
        const std::size_t mid = (low + high + 1) / 2;
        const std::string candidate = text.substr(0, mid) + ellipsis;
        if (ImGui::CalcTextSize(candidate.c_str()).x <= maxWidth) {
            low = mid;
        } else {
            high = mid - 1;
        }
    }
    return low == 0 ? ellipsis : (text.substr(0, low) + ellipsis);
}

}

BoxWidgets::BoxWidgets(const theme::ThemeEngine& theme)
    : theme_(theme) {}

ImVec4 BoxWidgets::fileIconColor(const std::string& languageId) const {
    const auto& p = theme_.palette();
    if (languageId == "cpp" || languageId == "csharp" || languageId == "glsl") {
        return p.syntaxKeyword;
    }
    if (languageId == "cmake" || languageId == "rust" || languageId == "go") {
        return p.syntaxType;
    }
    if (languageId == "gradle" || languageId == "kotlin" || languageId == "typescript") {
        return p.syntaxPreprocessor;
    }
    if (languageId == "java" || languageId == "python" || languageId == "javascript") {
        return p.syntaxString;
    }
    if (languageId == "json" || languageId == "yaml" || languageId == "toml" || languageId == "sql") {
        return p.syntaxNumber;
    }
    if (languageId == "shell" || languageId == "html" || languageId == "css" || languageId == "xml") {
        return p.syntaxFunction;
    }
    return p.textMuted;
}

bool BoxWidgets::beginBox(
    const char* id,
    const ImVec2& size,
    bool scrollable,
    ImVec2 padding) const {
    const auto& p = theme_.palette();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.boxBg);
    ImGui::PushStyleColor(ImGuiCol_Border, p.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
    const ImGuiWindowFlags flags = scrollable
                                       ? ImGuiWindowFlags_None
                                       : (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    return ImGui::BeginChild(id, size, ImGuiChildFlags_Borders, flags);
}

void BoxWidgets::endBox() const {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

bool BoxWidgets::beginSubBox(const char* id, const ImVec2& size, ImVec2 padding) const {
    const auto& p = theme_.palette();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    ImGui::PushStyleColor(ImGuiCol_Border, p.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
    ImGuiChildFlags childFlags = ImGuiChildFlags_Borders;
    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_None;
    if (size.y <= 0.0f) {
        childFlags |= ImGuiChildFlags_AutoResizeY;
        windowFlags |= ImGuiWindowFlags_NoScrollbar;
    }
    return ImGui::BeginChild(id, size, childFlags, windowFlags);
}

void BoxWidgets::endSubBox() const {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

void BoxWidgets::boxHeaderBar(const std::string& title, const std::string& rightMeta) const {
    const auto& p = theme_.palette();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float availW = std::max(ImGui::GetContentRegionAvail().x, 40.0f);
    const float height = 27.0f;

    draw->AddRectFilled(pos, ImVec2(pos.x + availW, pos.y + height), ImGui::GetColorU32(p.headerBg));
    draw->AddLine(
        ImVec2(pos.x, pos.y + height - 1.0f),
        ImVec2(pos.x + availW, pos.y + height - 1.0f),
        ImGui::GetColorU32(p.borderSubtle));

    const float textY = pos.y + (height - ImGui::GetTextLineHeight()) * 0.5f;
    const float maxTitleW = std::max(availW - 20.0f, 16.0f);
    const std::string visibleTitle = truncateTextToWidth(title, maxTitleW);
    const ImVec2 titleSize = ImGui::CalcTextSize(visibleTitle.c_str());
    draw->AddText(ImVec2(pos.x + 10.0f, textY), ImGui::GetColorU32(p.textSecondary), visibleTitle.c_str());

    bool metaTruncated = false;
    if (!rightMeta.empty()) {
        const float minMetaX = pos.x + 10.0f + titleSize.x + 12.0f;
        const float maxMetaW = (pos.x + availW - 10.0f) - minMetaX;
        if (maxMetaW > 18.0f) {
            const std::string visibleMeta = truncateTextToWidth(rightMeta, maxMetaW, &metaTruncated);
            if (!visibleMeta.empty()) {
                const ImVec2 metaSize = ImGui::CalcTextSize(visibleMeta.c_str());
                draw->AddText(
                    ImVec2(pos.x + availW - metaSize.x - 10.0f, textY),
                    ImGui::GetColorU32(p.textMuted),
                    visibleMeta.c_str());
            }
        } else {
            metaTruncated = true;
        }
    }

    ImGui::Dummy(ImVec2(availW, height));
    if (metaTruncated && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", rightMeta.c_str());
    }
}

bool BoxWidgets::boxCollapsibleSection(const std::string& id, const std::string& title, bool& open) const {
    const auto& p = theme_.palette();
    const float availW = std::max(ImGui::GetContentRegionAvail().x, 40.0f);
    const float height = 24.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    if (ImGui::InvisibleButton(id.c_str(), ImVec2(availW, height))) {
        open = !open;
    }
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + availW, pos.y + height);
    draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(hovered ? p.hoverBg : p.headerBg), 2.0f);
    draw->AddRect(pos, maxPos, ImGui::GetColorU32(p.borderSubtle), 2.0f);

    const float midY = pos.y + height * 0.5f;
    const ImU32 chevCol = ImGui::GetColorU32(p.textSecondary);
    if (open) {
        draw->AddTriangleFilled(
            ImVec2(pos.x + 7.0f, midY - 2.0f),
            ImVec2(pos.x + 13.0f, midY - 2.0f),
            ImVec2(pos.x + 10.0f, midY + 3.0f),
            chevCol);
    } else {
        draw->AddTriangleFilled(
            ImVec2(pos.x + 8.0f, midY - 3.5f),
            ImVec2(pos.x + 13.0f, midY),
            ImVec2(pos.x + 8.0f, midY + 3.5f),
            chevCol);
    }

    draw->AddText(
        ImVec2(pos.x + 20.0f, pos.y + (height - ImGui::GetTextLineHeight()) * 0.5f),
        ImGui::GetColorU32(p.textSecondary),
        title.c_str());
    return open;
}

bool BoxWidgets::boxButton(
    const std::string& label,
    const ImVec2& size,
    bool active,
    bool disabled) const {
    const auto& p = theme_.palette();
    ImGui::BeginDisabled(disabled);

    ImGui::PushStyleColor(ImGuiCol_Button, active ? p.activeBg : p.elevatedBg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, p.hoverBg);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, p.activeBg);
    ImGui::PushStyleColor(ImGuiCol_Border, active ? p.accent : p.borderSubtle);
    ImGui::PushStyleColor(ImGuiCol_Text, active ? p.textPrimary : p.textSecondary);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 3.0f));

    ImVec2 effectiveSize = size;
    if (effectiveSize.x == 0.0f) {
        effectiveSize.x = ImGui::CalcTextSize(label.c_str(), nullptr, true).x + 18.0f;
    }

    const bool clicked = ImGui::Button(label.c_str(), effectiveSize);

    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(5);
    ImGui::EndDisabled();
    return clicked;
}

bool BoxWidgets::boxMenuButton(const std::string& label, bool active) const {
    const auto& p = theme_.palette();
    const ImVec2 textSize = ImGui::CalcTextSize(label.c_str(), nullptr, true);
    const ImVec2 btnSize(textSize.x + 16.0f, 22.0f);
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    const bool clicked = ImGui::InvisibleButton(("##menu_" + label).c_str(), btnSize);
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + btnSize.x, pos.y + btnSize.y);
    if (active || hovered) {
        draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(active ? p.activeBg : p.hoverBg), 3.0f);
        draw->AddRect(pos, maxPos, ImGui::GetColorU32(p.borderSubtle), 3.0f);
    }
    const std::size_t sep = label.find("##");
    const std::string visible = (sep == std::string::npos) ? label : label.substr(0, sep);
    draw->AddText(
        ImVec2(pos.x + 8.0f, pos.y + (btnSize.y - textSize.y) * 0.5f),
        ImGui::GetColorU32(active || hovered ? p.textPrimary : p.textSecondary),
        visible.c_str());
    return clicked;
}

bool BoxWidgets::boxActivityButton(
    const std::string& id,
    ActivityIcon icon,
    const std::string& tooltip,
    bool active) const {
    const auto& p = theme_.palette();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 btnSize(32.0f, 32.0f);

    const bool clicked = ImGui::InvisibleButton(id.c_str(), btnSize);
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + btnSize.x, pos.y + btnSize.y);

    if (active || hovered) {
        draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(active ? p.activeBg : p.hoverBg), 3.0f);
        draw->AddRect(pos, maxPos, ImGui::GetColorU32(active ? p.borderStrong : p.borderSubtle), 3.0f);
    }

    if (active) {
        draw->AddRectFilled(
            ImVec2(pos.x, pos.y + 5.0f),
            ImVec2(pos.x + 2.0f, maxPos.y - 5.0f),
            ImGui::GetColorU32(p.accent),
            1.0f);
    }

    const ImU32 col = ImGui::GetColorU32(active || hovered ? p.textPrimary : p.textSecondary);
    const float cx = pos.x + btnSize.x * 0.5f;
    const float cy = pos.y + btnSize.y * 0.5f;

    switch (icon) {
        case ActivityIcon::Explorer: {
            draw->AddRect(ImVec2(cx - 7.0f, cy - 7.0f), ImVec2(cx + 3.0f, cy + 5.0f), col, 1.0f, 0, 1.3f);
            draw->AddRectFilled(ImVec2(cx - 3.0f, cy - 3.0f), ImVec2(cx + 7.0f, cy + 7.0f),
                                ImGui::GetColorU32(active ? p.activeBg : (hovered ? p.hoverBg : p.boxBg)));
            draw->AddRect(ImVec2(cx - 3.0f, cy - 3.0f), ImVec2(cx + 7.0f, cy + 7.0f), col, 1.0f, 0, 1.3f);
            break;
        }
        case ActivityIcon::Search: {
            draw->AddCircle(ImVec2(cx - 2.0f, cy - 2.0f), 5.5f, col, 16, 1.5f);
            draw->AddLine(ImVec2(cx + 2.0f, cy + 2.0f), ImVec2(cx + 7.0f, cy + 7.0f), col, 1.8f);
            break;
        }
        case ActivityIcon::SourceControl: {
            draw->AddCircle(ImVec2(cx - 4.5f, cy - 5.0f), 2.3f, col, 12, 1.4f);
            draw->AddCircle(ImVec2(cx - 4.5f, cy + 5.0f), 2.3f, col, 12, 1.4f);
            draw->AddCircle(ImVec2(cx + 4.5f, cy - 1.5f), 2.3f, col, 12, 1.4f);
            draw->AddLine(ImVec2(cx - 4.5f, cy - 2.7f), ImVec2(cx - 4.5f, cy + 2.7f), col, 1.4f);
            draw->AddLine(ImVec2(cx - 2.2f, cy + 3.5f), ImVec2(cx + 3.0f, cy + 0.5f), col, 1.4f);
            break;
        }
        case ActivityIcon::Project: {
            draw->AddRect(ImVec2(cx - 7.0f, cy - 7.0f), ImVec2(cx - 1.0f, cy - 1.0f), col, 1.0f, 0, 1.3f);
            draw->AddRect(ImVec2(cx + 1.0f, cy - 7.0f), ImVec2(cx + 7.0f, cy - 1.0f), col, 1.0f, 0, 1.3f);
            draw->AddRect(ImVec2(cx - 7.0f, cy + 1.0f), ImVec2(cx - 1.0f, cy + 7.0f), col, 1.0f, 0, 1.3f);
            draw->AddRect(ImVec2(cx + 1.0f, cy + 1.0f), ImVec2(cx + 7.0f, cy + 7.0f), col, 1.0f, 0, 1.3f);
            break;
        }
        case ActivityIcon::Ax: {
            draw->AddRect(ImVec2(cx - 7.5f, cy - 6.0f), ImVec2(cx + 7.5f, cy + 6.0f), col, 2.0f, 0, 1.3f);
            draw->AddLine(ImVec2(cx - 4.5f, cy - 2.0f), ImVec2(cx - 1.5f, cy + 0.5f), col, 1.4f);
            draw->AddLine(ImVec2(cx - 1.5f, cy + 0.5f), ImVec2(cx - 4.5f, cy + 3.0f), col, 1.4f);
            draw->AddLine(ImVec2(cx + 0.5f, cy + 3.0f), ImVec2(cx + 4.5f, cy + 3.0f), col, 1.4f);
            break;
        }
    }

    if (hovered && !tooltip.empty()) {
        ImGui::SetTooltip("%s", tooltip.c_str());
    }
    return clicked;
}

bool BoxWidgets::boxPaneToggle(
    const std::string& id,
    PaneIcon icon,
    const std::string& tooltip,
    bool active) const {
    const auto& p = theme_.palette();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 btnSize(24.0f, 22.0f);

    const bool clicked = ImGui::InvisibleButton(id.c_str(), btnSize);
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + btnSize.x, pos.y + btnSize.y);
    if (hovered) {
        draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(p.hoverBg), 3.0f);
    }

    const ImVec2 boxMin(pos.x + 5.0f, pos.y + 5.0f);
    const ImVec2 boxMax(pos.x + 19.0f, pos.y + 17.0f);
    const ImU32 stroke = ImGui::GetColorU32(active || hovered ? p.textPrimary : p.textMuted);
    const ImU32 fill = ImGui::GetColorU32(active ? p.textSecondary : ImVec4(0, 0, 0, 0));

    draw->AddRect(boxMin, boxMax, stroke, 1.0f, 0, 1.1f);
    switch (icon) {
        case PaneIcon::LeftSidebar:
            if (active) {
                draw->AddRectFilled(boxMin, ImVec2(boxMin.x + 4.5f, boxMax.y), fill);
            } else {
                draw->AddLine(ImVec2(boxMin.x + 4.5f, boxMin.y), ImVec2(boxMin.x + 4.5f, boxMax.y), stroke);
            }
            break;
        case PaneIcon::BottomPanel:
            if (active) {
                draw->AddRectFilled(ImVec2(boxMin.x, boxMax.y - 4.0f), boxMax, fill);
            } else {
                draw->AddLine(ImVec2(boxMin.x, boxMax.y - 4.0f), ImVec2(boxMax.x, boxMax.y - 4.0f), stroke);
            }
            break;
        case PaneIcon::RightSidebar:
            if (active) {
                draw->AddRectFilled(ImVec2(boxMax.x - 4.5f, boxMin.y), boxMax, fill);
            } else {
                draw->AddLine(ImVec2(boxMax.x - 4.5f, boxMin.y), ImVec2(boxMax.x - 4.5f, boxMax.y), stroke);
            }
            break;
    }

    if (hovered && !tooltip.empty()) {
        ImGui::SetTooltip("%s", tooltip.c_str());
    }
    return clicked;
}

bool BoxWidgets::boxTab(
    const std::string& id,
    const std::string& label,
    bool active,
    bool dirty,
    bool* closeRequested,
    bool agentPending) const {
    const auto& p = theme_.palette();
    const ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
    const float closeAreaW = closeRequested != nullptr ? 20.0f : 0.0f;
    const float dotW = (dirty || agentPending) ? 10.0f : 0.0f;
    const float tabW = std::max(textSize.x + 22.0f + closeAreaW + dotW, 76.0f);
    const float tabH = 28.0f;

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(id.c_str(), ImVec2(tabW, tabH));
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + tabW, pos.y + tabH);

    const ImVec4 bg = active ? p.boxBg : (hovered ? p.elevatedBg : p.headerBg);
    draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(bg));
    draw->AddLine(
        ImVec2(maxPos.x - 1.0f, pos.y),
        ImVec2(maxPos.x - 1.0f, maxPos.y),
        ImGui::GetColorU32(p.borderSubtle));
    if (!active) {
        draw->AddLine(
            ImVec2(pos.x, maxPos.y - 1.0f),
            ImVec2(maxPos.x, maxPos.y - 1.0f),
            ImGui::GetColorU32(p.borderSubtle));
    } else {
        draw->AddRectFilled(
            ImVec2(pos.x, pos.y),
            ImVec2(maxPos.x, pos.y + 2.0f),
            ImGui::GetColorU32(agentPending ? p.agentPending : p.accent));
    }

    float cursorX = pos.x + 10.0f;
    if (agentPending || dirty) {
        draw->AddCircleFilled(
            ImVec2(cursorX + 3.0f, pos.y + tabH * 0.5f),
            3.0f,
            ImGui::GetColorU32(agentPending ? p.agentPending : p.statusWarn));
        cursorX += 10.0f;
    }

    const ImVec4 tabTextCol = agentPending
                                  ? p.agentPending
                                  : (active ? p.textPrimary : p.textSecondary);
    draw->AddText(
        ImVec2(cursorX, pos.y + (tabH - textSize.y) * 0.5f),
        ImGui::GetColorU32(tabTextCol),
        label.c_str());

    if (closeRequested != nullptr) {
        const ImVec2 closeMin(maxPos.x - 20.0f, pos.y + 6.0f);
        const ImVec2 closeMax(maxPos.x - 4.0f, maxPos.y - 6.0f);
        const ImVec2 mouse = ImGui::GetMousePos();
        const bool overClose =
            mouse.x >= closeMin.x && mouse.x <= closeMax.x &&
            mouse.y >= closeMin.y && mouse.y <= closeMax.y;
        if (overClose) {
            draw->AddRectFilled(closeMin, closeMax, ImGui::GetColorU32(p.hoverBg), 2.0f);
        }
        if (hovered || active) {
            draw->AddText(
                ImVec2(closeMin.x + 4.0f, pos.y + (tabH - textSize.y) * 0.5f - 1.0f),
                ImGui::GetColorU32(overClose ? p.textPrimary : p.textMuted),
                "x");
        }
        if (clicked && overClose) {
            *closeRequested = true;
            return false;
        }
    }

    return clicked;
}

bool BoxWidgets::boxTreeRow(
    const std::string& id,
    int depth,
    const std::string& label,
    const std::string& languageId,
    bool isDirectory,
    bool expanded,
    bool selected,
    const ImVec4* statusColor,
    const std::string& statusBadge) const {
    const auto& p = theme_.palette();
    const float availW = std::max(ImGui::GetContentRegionAvail().x, 40.0f);
    const float rowH = 22.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    const bool clicked = ImGui::InvisibleButton(id.c_str(), ImVec2(availW, rowH));
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + availW, pos.y + rowH);

    if (selected) {
        draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(p.activeBg), 2.0f);
        draw->AddRectFilled(
            ImVec2(pos.x, pos.y + 2.0f),
            ImVec2(pos.x + 2.0f, maxPos.y - 2.0f),
            ImGui::GetColorU32(statusColor != nullptr ? *statusColor : p.accent));
    } else if (hovered) {
        draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(p.hoverBg), 2.0f);
    }

    const float indentStep = 14.0f;
    for (int d = 0; d < depth; ++d) {
        const float gx = pos.x + 12.0f + static_cast<float>(d) * indentStep;
        draw->AddLine(
            ImVec2(gx, pos.y),
            ImVec2(gx, maxPos.y),
            ImGui::GetColorU32(p.borderSubtle));
    }

    const float baseX = pos.x + 8.0f + static_cast<float>(depth) * indentStep;
    const float midY = pos.y + rowH * 0.5f;

    if (isDirectory) {
        const ImU32 chevCol = ImGui::GetColorU32(p.textMuted);
        if (expanded) {
            draw->AddTriangleFilled(
                ImVec2(baseX, midY - 2.0f),
                ImVec2(baseX + 7.0f, midY - 2.0f),
                ImVec2(baseX + 3.5f, midY + 3.0f),
                chevCol);
        } else {
            draw->AddTriangleFilled(
                ImVec2(baseX + 1.0f, midY - 3.5f),
                ImVec2(baseX + 6.0f, midY),
                ImVec2(baseX + 1.0f, midY + 3.5f),
                chevCol);
        }

        const float fx = baseX + 11.0f;
        const float fy = midY - 5.0f;
        const ImU32 folderCol = ImGui::GetColorU32(
            expanded ? ImVec4(0.68f, 0.62f, 0.48f, 1.0f) : ImVec4(0.56f, 0.53f, 0.44f, 1.0f));
        draw->AddRectFilled(ImVec2(fx, fy), ImVec2(fx + 5.5f, fy + 2.5f), folderCol, 1.0f);
        draw->AddRectFilled(ImVec2(fx, fy + 2.0f), ImVec2(fx + 12.0f, fy + 10.0f), folderCol, 1.5f);
    } else {
        const float fx = baseX + 12.0f;
        const float fy = midY - 5.5f;
        const ImU32 outline = ImGui::GetColorU32(statusColor != nullptr ? *statusColor : p.textMuted);
        const ImU32 langAccent = ImGui::GetColorU32(fileIconColor(languageId));

        draw->AddRect(ImVec2(fx, fy), ImVec2(fx + 9.5f, fy + 11.0f), outline, 1.0f);
        draw->AddRectFilled(ImVec2(fx + 2.0f, fy + 6.5f), ImVec2(fx + 7.5f, fy + 8.5f), langAccent);
        draw->AddLine(ImVec2(fx + 2.0f, fy + 3.5f), ImVec2(fx + 6.5f, fy + 3.5f), outline);
    }

    const float labelX = baseX + 27.0f;
    const float textY = pos.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f;
    const ImVec4 labelCol = statusColor != nullptr
                                ? *statusColor
                                : (selected ? p.textPrimary : (isDirectory ? p.textPrimary : p.textSecondary));
    draw->AddText(ImVec2(labelX, textY), ImGui::GetColorU32(labelCol), label.c_str());

    if (!statusBadge.empty()) {
        const ImVec2 badgeSize = ImGui::CalcTextSize(statusBadge.c_str());
        draw->AddText(
            ImVec2(maxPos.x - badgeSize.x - 8.0f, textY),
            ImGui::GetColorU32(statusColor != nullptr ? *statusColor : p.textMuted),
            statusBadge.c_str());
    }

    return clicked;
}

bool BoxWidgets::boxListRow(
    const std::string& id,
    const std::string& primary,
    const std::string& secondary,
    bool selected,
    const ImVec4* primaryColor) const {
    const auto& p = theme_.palette();
    const float availW = std::max(ImGui::GetContentRegionAvail().x, 40.0f);
    const float rowH = 23.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    const bool clicked = ImGui::InvisibleButton(id.c_str(), ImVec2(availW, rowH));
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + availW, pos.y + rowH);

    if (selected) {
        draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(p.activeBg), 2.0f);
        draw->AddRectFilled(
            ImVec2(pos.x, pos.y + 2.0f),
            ImVec2(pos.x + 2.0f, maxPos.y - 2.0f),
            ImGui::GetColorU32(primaryColor != nullptr ? *primaryColor : p.accent));
    } else if (hovered) {
        draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(p.hoverBg), 2.0f);
    }

    const float textY = pos.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f;
    draw->AddText(
        ImVec2(pos.x + 8.0f, textY),
        ImGui::GetColorU32(primaryColor != nullptr ? *primaryColor : p.textPrimary),
        primary.c_str());

    if (!secondary.empty()) {
        const ImVec2 secSize = ImGui::CalcTextSize(secondary.c_str());
        draw->AddText(
            ImVec2(maxPos.x - secSize.x - 8.0f, textY),
            ImGui::GetColorU32(primaryColor != nullptr ? *primaryColor : p.textMuted),
            secondary.c_str());
    }

    return clicked;
}

void BoxWidgets::boxKeyValueRow(const std::string& key, const std::string& value) const {
    const auto& p = theme_.palette();
    const float availW = std::max(ImGui::GetContentRegionAvail().x, 40.0f);
    const float rowH = 22.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 maxPos(pos.x + availW, pos.y + rowH);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddLine(
        ImVec2(pos.x, maxPos.y - 1.0f),
        ImVec2(maxPos.x, maxPos.y - 1.0f),
        ImGui::GetColorU32(p.borderSubtle));

    const float textY = pos.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f;
    const float maxKeyW = std::max(availW * 0.55f, 36.0f);
    const std::string visibleKey = truncateTextToWidth(key, maxKeyW);
    const ImVec2 keySize = ImGui::CalcTextSize(visibleKey.c_str());
    draw->AddText(ImVec2(pos.x + 6.0f, textY), ImGui::GetColorU32(p.textMuted), visibleKey.c_str());

    const float minValX = pos.x + 6.0f + keySize.x + 10.0f;
    const float maxValW = (maxPos.x - 6.0f) - minValX;
    bool valTruncated = false;
    if (maxValW > 14.0f) {
        const std::string visibleVal = truncateTextToWidth(value, maxValW, &valTruncated);
        if (!visibleVal.empty()) {
            const ImVec2 valSize = ImGui::CalcTextSize(visibleVal.c_str());
            draw->AddText(
                ImVec2(maxPos.x - valSize.x - 6.0f, textY),
                ImGui::GetColorU32(p.textPrimary),
                visibleVal.c_str());
        }
    } else if (!value.empty()) {
        valTruncated = true;
    }

    ImGui::Dummy(ImVec2(availW, rowH));
    if (valTruncated && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", value.c_str());
    }
}

bool BoxWidgets::statusSegment(
    const std::string& id,
    const std::string& text,
    bool clickable,
    bool emphasized) const {
    const auto& p = theme_.palette();
    const ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
    const float segW = textSize.x + 14.0f;
    const float segH = 22.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    bool clicked = false;
    bool hovered = false;
    if (clickable) {
        clicked = ImGui::InvisibleButton(id.c_str(), ImVec2(segW, segH));
        hovered = ImGui::IsItemHovered();
    } else {
        ImGui::Dummy(ImVec2(segW, segH));
    }

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 maxPos(pos.x + segW, pos.y + segH);
    if (hovered) {
        draw->AddRectFilled(pos, maxPos, ImGui::GetColorU32(p.hoverBg));
    }
    draw->AddLine(
        ImVec2(maxPos.x - 1.0f, pos.y + 4.0f),
        ImVec2(maxPos.x - 1.0f, maxPos.y - 4.0f),
        ImGui::GetColorU32(p.borderSubtle));
    draw->AddText(
        ImVec2(pos.x + 7.0f, pos.y + (segH - textSize.y) * 0.5f),
        ImGui::GetColorU32(emphasized ? p.textPrimary : p.textSecondary),
        text.c_str());

    return clicked;
}

bool BoxWidgets::verticalSplitter(const char* id, float height, float& deltaX) const {
    const auto& p = theme_.palette();
    const float thickness = 5.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    ImGui::InvisibleButton(id, ImVec2(thickness, height));
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();

    if (hovered || active) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float cx = pos.x + thickness * 0.5f;
        draw->AddLine(
            ImVec2(cx, pos.y + 2.0f),
            ImVec2(cx, pos.y + height - 2.0f),
            ImGui::GetColorU32(active ? p.accent : p.borderStrong),
            2.0f);
    }

    if (active) {
        deltaX = ImGui::GetIO().MouseDelta.x;
        return deltaX != 0.0f;
    }
    deltaX = 0.0f;
    return false;
}

bool BoxWidgets::horizontalSplitter(const char* id, float width, float& deltaY) const {
    const auto& p = theme_.palette();
    const float thickness = 5.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    ImGui::InvisibleButton(id, ImVec2(width, thickness));
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();

    if (hovered || active) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float cy = pos.y + thickness * 0.5f;
        draw->AddLine(
            ImVec2(pos.x + 2.0f, cy),
            ImVec2(pos.x + width - 2.0f, cy),
            ImGui::GetColorU32(active ? p.accent : p.borderStrong),
            2.0f);
    }

    if (active) {
        deltaY = ImGui::GetIO().MouseDelta.y;
        return deltaY != 0.0f;
    }
    deltaY = 0.0f;
    return false;
}

}
