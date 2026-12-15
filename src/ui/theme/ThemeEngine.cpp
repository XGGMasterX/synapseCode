#include "synapse/ui/theme/ThemeEngine.hpp"

#include <filesystem>
#include <vector>

namespace synapse::ui::theme {

namespace {

std::filesystem::path findFirstExistingFont(const std::vector<const char*>& candidates) {
    for (const char* pathStr : candidates) {
        std::error_code ec;
        const std::filesystem::path p(pathStr);
        if (std::filesystem::is_regular_file(p, ec)) {
            return p;
        }
    }
    return {};
}

}

void ThemeEngine::applyStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(6.0f, 6.0f);
    style.FramePadding = ImVec2(8.0f, 4.0f);
    style.CellPadding = ImVec2(6.0f, 4.0f);
    style.ItemSpacing = ImVec2(6.0f, 4.0f);
    style.ItemInnerSpacing = ImVec2(5.0f, 4.0f);
    style.ScrollbarSize = 10.0f;
    style.GrabMinSize = 8.0f;

    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.TabBorderSize = 1.0f;

    style.WindowRounding = 0.0f;
    style.ChildRounding = 3.0f;
    style.FrameRounding = 3.0f;
    style.PopupRounding = 4.0f;
    style.ScrollbarRounding = 3.0f;
    style.GrabRounding = 2.0f;
    style.TabRounding = 2.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = palette_.textPrimary;
    colors[ImGuiCol_TextDisabled] = palette_.textMuted;
    colors[ImGuiCol_WindowBg] = palette_.canvasBg;
    colors[ImGuiCol_ChildBg] = palette_.boxBg;
    colors[ImGuiCol_PopupBg] = palette_.headerBg;
    colors[ImGuiCol_Border] = palette_.borderSubtle;
    colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

    colors[ImGuiCol_FrameBg] = palette_.inputBg;
    colors[ImGuiCol_FrameBgHovered] = palette_.elevatedBg;
    colors[ImGuiCol_FrameBgActive] = palette_.activeBg;

    colors[ImGuiCol_TitleBg] = palette_.headerBg;
    colors[ImGuiCol_TitleBgActive] = palette_.headerBg;
    colors[ImGuiCol_TitleBgCollapsed] = palette_.headerBg;

    colors[ImGuiCol_ScrollbarBg] = palette_.boxBg;
    colors[ImGuiCol_ScrollbarGrab] = palette_.borderSubtle;
    colors[ImGuiCol_ScrollbarGrabHovered] = palette_.borderStrong;
    colors[ImGuiCol_ScrollbarGrabActive] = palette_.textMuted;

    colors[ImGuiCol_CheckMark] = palette_.accent;
    colors[ImGuiCol_SliderGrab] = palette_.borderStrong;
    colors[ImGuiCol_SliderGrabActive] = palette_.accent;

    colors[ImGuiCol_Button] = palette_.elevatedBg;
    colors[ImGuiCol_ButtonHovered] = palette_.hoverBg;
    colors[ImGuiCol_ButtonActive] = palette_.activeBg;

    colors[ImGuiCol_Header] = palette_.elevatedBg;
    colors[ImGuiCol_HeaderHovered] = palette_.hoverBg;
    colors[ImGuiCol_HeaderActive] = palette_.activeBg;

    colors[ImGuiCol_Separator] = palette_.borderSubtle;
    colors[ImGuiCol_SeparatorHovered] = palette_.borderStrong;
    colors[ImGuiCol_SeparatorActive] = palette_.accent;

    colors[ImGuiCol_TextSelectedBg] = palette_.editorSelection;
}

void ThemeEngine::loadFonts(float uiFontSize, float codeFontSize) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    const auto uiFontPath = findFirstExistingFont({
        "/usr/share/fonts/truetype/inter/Inter-Regular.ttf",
        "/usr/share/fonts/opentype/inter/Inter-Regular.otf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    });

    const auto codeFontPath = findFirstExistingFont({
        "/usr/share/fonts/truetype/firacode/FiraCode-Regular.ttf",
        "/usr/share/fonts/opentype/firacode/FiraCode-Regular.otf",
        "/usr/share/fonts/truetype/hack/Hack-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
    });

    if (!uiFontPath.empty()) {
        uiFont_ = io.Fonts->AddFontFromFileTTF(uiFontPath.string().c_str(), uiFontSize);
    } else {
        uiFont_ = io.Fonts->AddFontDefault();
    }

    if (!codeFontPath.empty()) {
        codeFont_ = io.Fonts->AddFontFromFileTTF(codeFontPath.string().c_str(), codeFontSize);
    } else {
        codeFont_ = uiFont_;
    }
}

const BoxPalette& ThemeEngine::palette() const noexcept {
    return palette_;
}

ImFont* ThemeEngine::uiFont() const noexcept {
    return uiFont_;
}

ImFont* ThemeEngine::codeFont() const noexcept {
    return codeFont_;
}

}
