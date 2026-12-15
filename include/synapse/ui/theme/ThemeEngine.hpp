#pragma once

#include "synapse/core/theme/ThemeDefinition.hpp"

#include <imgui.h>

namespace synapse::ui::theme {

struct BoxPalette {
    ImVec4 canvasBg{0.071f, 0.071f, 0.078f, 1.0f};
    ImVec4 boxBg{0.102f, 0.102f, 0.114f, 1.0f};
    ImVec4 headerBg{0.125f, 0.125f, 0.141f, 1.0f};
    ImVec4 elevatedBg{0.153f, 0.153f, 0.173f, 1.0f};
    ImVec4 hoverBg{0.176f, 0.176f, 0.200f, 1.0f};
    ImVec4 activeBg{0.196f, 0.208f, 0.235f, 1.0f};
    ImVec4 inputBg{0.082f, 0.082f, 0.094f, 1.0f};
    ImVec4 editorLineHighlight{0.133f, 0.137f, 0.153f, 1.0f};
    ImVec4 editorSelection{0.212f, 0.278f, 0.365f, 0.65f};

    ImVec4 borderSubtle{0.176f, 0.176f, 0.200f, 1.0f};
    ImVec4 borderStrong{0.251f, 0.251f, 0.286f, 1.0f};

    ImVec4 accent{0.345f, 0.510f, 0.710f, 1.0f};
    ImVec4 accentMuted{0.235f, 0.341f, 0.471f, 0.45f};
    ImVec4 statusOk{0.388f, 0.620f, 0.478f, 1.0f};
    ImVec4 statusWarn{0.780f, 0.604f, 0.322f, 1.0f};
    ImVec4 statusError{0.769f, 0.388f, 0.420f, 1.0f};

    ImVec4 agentPending{0.627f, 0.510f, 0.812f, 1.0f};
    ImVec4 gitCreated{0.408f, 0.639f, 0.467f, 1.0f};
    ImVec4 gitModified{0.812f, 0.576f, 0.353f, 1.0f};
    ImVec4 gitDeleted{0.780f, 0.404f, 0.435f, 1.0f};

    ImVec4 diffRemovedBg{0.780f, 0.345f, 0.384f, 0.16f};
    ImVec4 diffRemovedKeepBg{0.780f, 0.345f, 0.384f, 0.07f};
    ImVec4 diffAddedBg{0.365f, 0.639f, 0.443f, 0.16f};
    ImVec4 diffStruckBg{0.145f, 0.145f, 0.161f, 0.70f};

    ImVec4 textPrimary{0.835f, 0.843f, 0.863f, 1.0f};
    ImVec4 textSecondary{0.600f, 0.616f, 0.655f, 1.0f};
    ImVec4 textMuted{0.427f, 0.443f, 0.486f, 1.0f};

    ImVec4 syntaxKeyword{0.486f, 0.655f, 0.851f, 1.0f};
    ImVec4 syntaxType{0.404f, 0.690f, 0.647f, 1.0f};
    ImVec4 syntaxString{0.761f, 0.592f, 0.486f, 1.0f};
    ImVec4 syntaxNumber{0.620f, 0.722f, 0.588f, 1.0f};
    ImVec4 syntaxComment{0.416f, 0.439f, 0.478f, 1.0f};
    ImVec4 syntaxPreprocessor{0.659f, 0.541f, 0.753f, 1.0f};
    ImVec4 syntaxFunction{0.820f, 0.780f, 0.596f, 1.0f};
};

class ThemeEngine {
public:
    void applyStyle();
    void applyTheme(const core::theme::ThemeDefinition& definition);
    void loadFonts(float uiFontSize = 14.0f, float codeFontSize = 14.5f);

    const BoxPalette& palette() const noexcept;
    ImFont* uiFont() const noexcept;
    ImFont* codeFont() const noexcept;

private:
    BoxPalette palette_;
    ImFont* uiFont_{nullptr};
    ImFont* codeFont_{nullptr};
};

}
