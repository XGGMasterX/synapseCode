#pragma once

#include <imgui.h>

namespace synapse::ui::theme {

struct BoxPalette {
    ImVec4 canvasBg{0.067f, 0.075f, 0.094f, 1.0f};
    ImVec4 panelBg{0.094f, 0.106f, 0.133f, 1.0f};
    ImVec4 cardBg{0.122f, 0.137f, 0.173f, 1.0f};
    ImVec4 cardHoverBg{0.157f, 0.176f, 0.224f, 1.0f};
    ImVec4 cardActiveBg{0.165f, 0.212f, 0.294f, 1.0f};
    ImVec4 inputBg{0.078f, 0.086f, 0.110f, 1.0f};
    ImVec4 borderSubtle{0.200f, 0.224f, 0.278f, 1.0f};
    ImVec4 borderStrong{0.286f, 0.322f, 0.400f, 1.0f};
    ImVec4 accent{0.235f, 0.569f, 0.961f, 1.0f};
    ImVec4 accentSoft{0.235f, 0.569f, 0.961f, 0.20f};
    ImVec4 success{0.196f, 0.741f, 0.490f, 1.0f};
    ImVec4 warning{0.937f, 0.678f, 0.251f, 1.0f};
    ImVec4 danger{0.910f, 0.325f, 0.369f, 1.0f};
    ImVec4 textPrimary{0.922f, 0.937f, 0.965f, 1.0f};
    ImVec4 textSecondary{0.620f, 0.663f, 0.745f, 1.0f};
    ImVec4 textMuted{0.447f, 0.486f, 0.565f, 1.0f};

    ImVec4 syntaxKeyword{0.486f, 0.678f, 0.988f, 1.0f};
    ImVec4 syntaxType{0.345f, 0.800f, 0.725f, 1.0f};
    ImVec4 syntaxString{0.620f, 0.847f, 0.545f, 1.0f};
    ImVec4 syntaxNumber{0.937f, 0.710f, 0.435f, 1.0f};
    ImVec4 syntaxComment{0.459f, 0.506f, 0.588f, 1.0f};
    ImVec4 syntaxPreprocessor{0.788f, 0.569f, 0.965f, 1.0f};
    ImVec4 syntaxFunction{0.957f, 0.824f, 0.525f, 1.0f};
};

class ThemeEngine {
public:
    void applyStyle();
    void loadFonts(float uiFontSize = 15.0f, float codeFontSize = 15.0f);

    const BoxPalette& palette() const noexcept;
    ImFont* uiFont() const noexcept;
    ImFont* codeFont() const noexcept;

private:
    BoxPalette palette_;
    ImFont* uiFont_{nullptr};
    ImFont* codeFont_{nullptr};
};

}
