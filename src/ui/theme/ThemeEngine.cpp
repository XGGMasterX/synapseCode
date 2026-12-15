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
    style.WindowPadding = ImVec2(10.0f, 10.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.CellPadding = ImVec2(8.0f, 6.0f);
    style.ItemSpacing = ImVec2(8.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 6.0f);
    style.ScrollbarSize = 11.0f;
    style.GrabMinSize = 10.0f;

    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.TabBorderSize = 1.0f;

    style.WindowRounding = 0.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 5.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = palette_.textPrimary;
    colors[ImGuiCol_TextDisabled] = palette_.textMuted;
    colors[ImGuiCol_WindowBg] = palette_.canvasBg;
    colors[ImGuiCol_ChildBg] = palette_.panelBg;
    colors[ImGuiCol_PopupBg] = palette_.cardBg;
    colors[ImGuiCol_Border] = palette_.borderSubtle;
    colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

    colors[ImGuiCol_FrameBg] = palette_.inputBg;
    colors[ImGuiCol_FrameBgHovered] = palette_.cardHoverBg;
    colors[ImGuiCol_FrameBgActive] = palette_.cardActiveBg;

    colors[ImGuiCol_TitleBg] = palette_.panelBg;
    colors[ImGuiCol_TitleBgActive] = palette_.panelBg;
    colors[ImGuiCol_TitleBgCollapsed] = palette_.panelBg;

    colors[ImGuiCol_ScrollbarBg] = palette_.panelBg;
    colors[ImGuiCol_ScrollbarGrab] = palette_.borderSubtle;
    colors[ImGuiCol_ScrollbarGrabHovered] = palette_.borderStrong;
    colors[ImGuiCol_ScrollbarGrabActive] = palette_.accent;

    colors[ImGuiCol_CheckMark] = palette_.accent;
    colors[ImGuiCol_SliderGrab] = palette_.accent;
    colors[ImGuiCol_SliderGrabActive] = palette_.accent;

    colors[ImGuiCol_Button] = palette_.cardBg;
    colors[ImGuiCol_ButtonHovered] = palette_.cardHoverBg;
    colors[ImGuiCol_ButtonActive] = palette_.cardActiveBg;

    colors[ImGuiCol_Header] = palette_.cardBg;
    colors[ImGuiCol_HeaderHovered] = palette_.cardHoverBg;
    colors[ImGuiCol_HeaderActive] = palette_.cardActiveBg;

    colors[ImGuiCol_Separator] = palette_.borderSubtle;
    colors[ImGuiCol_SeparatorHovered] = palette_.borderStrong;
    colors[ImGuiCol_SeparatorActive] = palette_.accent;

    colors[ImGuiCol_TextSelectedBg] = palette_.accentSoft;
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
