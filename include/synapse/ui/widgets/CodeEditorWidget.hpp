#pragma once

#include "synapse/core/diff/LineDiffEngine.hpp"
#include "synapse/core/editor/Document.hpp"
#include "synapse/core/syntax/SyntaxTokenizer.hpp"
#include "synapse/ui/theme/ThemeEngine.hpp"

#include <cstddef>
#include <imgui.h>
#include <optional>
#include <string>
#include <vector>

namespace synapse::ui::widgets {

class CodeEditorWidget {
public:
    CodeEditorWidget(
        const core::syntax::SyntaxTokenizerRegistry& tokenizers,
        const theme::ThemeEngine& theme);

    void setText(const std::string& content);
    std::string text() const;
    void setTabSize(int tabSize) noexcept;
    void setShowMinimap(bool show) noexcept;
    void setGitBaseContent(std::optional<std::string> headContent, bool markAllAdded = false);
    void jumpToLine(std::size_t oneBasedLine);
    void scrollToTopLine(std::size_t oneBasedLine);

    bool render(const char* id, const std::string& languageId, const ImVec2& size);

    core::editor::CursorPosition cursorPosition() const noexcept;
    std::size_t firstVisibleLine() const noexcept;

private:
    struct Coord {
        std::size_t line{0};
        std::size_t col{0};

        bool operator==(const Coord& other) const noexcept = default;
        bool operator<(const Coord& other) const noexcept {
            return line < other.line || (line == other.line && col < other.col);
        }
    };

    struct MinimapSpan {
        float xStart{0.0f};
        float width{0.0f};
        core::syntax::TokenKind kind{core::syntax::TokenKind::Plain};
    };

    bool hasSelection() const noexcept;
    void orderedSelection(Coord& start, Coord& end) const noexcept;
    void clearSelection() noexcept;
    void deleteSelection();
    void insertText(const std::string& str);
    std::string selectedText() const;
    Coord clampCoord(Coord c) const noexcept;
    Coord screenPosToCoord(
        const ImVec2& mousePos,
        const ImVec2& textOrigin,
        float charWidth,
        float lineHeight) const;
    ImVec4 colorForToken(core::syntax::TokenKind kind) const;
    void rebuildGitDiffIfNeeded();
    void renderPeekDiffPanel(float width);
    void rebuildMinimapCache(const std::string& languageId);
    void renderMinimap(
        const char* id,
        const ImVec2& size,
        float scrollY,
        float maxScrollY,
        float lineHeight,
        float editorWinH);

    const core::syntax::SyntaxTokenizerRegistry& tokenizers_;
    const theme::ThemeEngine& theme_;
    std::vector<std::string> lines_{""};
    Coord cursor_{0, 0};
    Coord selAnchor_{0, 0};
    int tabSize_{4};
    bool showMinimap_{true};
    bool focused_{false};
    bool ensureCursorVisible_{false};
    bool selectingWithMouse_{false};
    bool draggingMinimap_{false};
    float pendingScrollY_{-1.0f};
    std::optional<std::size_t> pendingScrollTopLine_;
    std::size_t lastFirstVisibleLine_{0};
    double lastInteractionTime_{0.0};
    bool minimapDirty_{true};
    std::string minimapLanguage_;
    std::vector<std::vector<MinimapSpan>> minimapSpans_;

    std::optional<std::string> gitBaseContent_;
    bool gitMarkAllAdded_{false};
    bool gitDiffDirty_{false};
    core::diff::LineDiffDocument gitLiveDiff_;
    std::vector<core::diff::LineChangeMarker> gutterMarkers_;
    int activePeekHunk_{-1};
};

}
