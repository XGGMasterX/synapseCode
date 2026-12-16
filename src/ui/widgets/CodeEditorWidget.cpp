#include "synapse/ui/widgets/CodeEditorWidget.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace synapse::ui::widgets {

namespace {

bool isWordChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

void appendUtf8(std::string& dst, unsigned int cp) {
    if (cp < 0x80) {
        dst.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        dst.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        dst.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        dst.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        dst.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        dst.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        dst.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

}

CodeEditorWidget::CodeEditorWidget(
    const core::syntax::SyntaxTokenizerRegistry& tokenizers,
    const theme::ThemeEngine& theme)
    : tokenizers_(tokenizers), theme_(theme) {}

void CodeEditorWidget::setText(const std::string& content) {
    lines_.clear();
    std::size_t start = 0;
    while (start <= content.size()) {
        const std::size_t nl = content.find('\n', start);
        if (nl == std::string::npos) {
            std::string line = content.substr(start);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            lines_.push_back(std::move(line));
            break;
        }
        std::string line = content.substr(start, nl - start);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines_.push_back(std::move(line));
        start = nl + 1;
    }
    if (lines_.empty()) {
        lines_.emplace_back();
    }
    cursor_ = clampCoord(cursor_);
    selAnchor_ = clampCoord(selAnchor_);
    minimapDirty_ = true;
    gitDiffDirty_ = true;
}

std::string CodeEditorWidget::text() const {
    std::ostringstream out;
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        out << lines_[i];
        if (i + 1 < lines_.size()) {
            out << '\n';
        }
    }
    return out.str();
}

void CodeEditorWidget::setTabSize(int tabSize) noexcept {
    const int clamped = std::clamp(tabSize, 2, 8);
    if (tabSize_ != clamped) {
        tabSize_ = clamped;
        minimapDirty_ = true;
    }
}

void CodeEditorWidget::setShowMinimap(bool show) noexcept {
    showMinimap_ = show;
}

void CodeEditorWidget::setGitBaseContent(std::optional<std::string> headContent, bool markAllAdded) {
    if (gitBaseContent_ == headContent && gitMarkAllAdded_ == markAllAdded) {
        return;
    }
    gitBaseContent_ = std::move(headContent);
    gitMarkAllAdded_ = markAllAdded;
    gitDiffDirty_ = true;
    activePeekHunk_ = -1;
}

void CodeEditorWidget::rebuildGitDiffIfNeeded() {
    if (!gitDiffDirty_) {
        return;
    }
    gitDiffDirty_ = false;
    gutterMarkers_.assign(lines_.size(), core::diff::LineChangeMarker{});
    gitLiveDiff_ = core::diff::LineDiffDocument{};

    if (gitMarkAllAdded_) {
        gitLiveDiff_ = core::diff::LineDiffEngine::compute("", text());
        gutterMarkers_ = core::diff::LineDiffEngine::computeGutterMarkers(gitLiveDiff_, lines_.size());
    } else if (gitBaseContent_.has_value()) {
        gitLiveDiff_ = core::diff::LineDiffEngine::compute(*gitBaseContent_, text());
        gutterMarkers_ = core::diff::LineDiffEngine::computeGutterMarkers(gitLiveDiff_, lines_.size());
    }

    if (activePeekHunk_ >= static_cast<int>(gitLiveDiff_.hunks.size())) {
        activePeekHunk_ = -1;
    }
}

void CodeEditorWidget::renderPeekDiffPanel(float width) {
    if (activePeekHunk_ < 0 || activePeekHunk_ >= static_cast<int>(gitLiveDiff_.hunks.size())) {
        return;
    }
    const auto& p = theme_.palette();
    const auto& hunk = gitLiveDiff_.hunks[static_cast<std::size_t>(activePeekHunk_)];

    std::size_t removedCount = 0;
    std::size_t addedCount = 0;
    for (std::size_t i = hunk.startLineIndex; i < hunk.endLineIndex && i < gitLiveDiff_.lines.size(); ++i) {
        if (gitLiveDiff_.lines[i].kind == core::diff::DiffLineKind::Removed) {
            ++removedCount;
        } else if (gitLiveDiff_.lines[i].kind == core::diff::DiffLineKind::Added) {
            ++addedCount;
        }
    }

    const float lineH = ImGui::GetTextLineHeight() + 3.0f;
    const std::size_t count = (hunk.endLineIndex > hunk.startLineIndex) ? (hunk.endLineIndex - hunk.startLineIndex) : 1;
    const float panelH = std::clamp(34.0f + static_cast<float>(count) * lineH, 72.0f, 210.0f);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    ImGui::PushStyleColor(ImGuiCol_Border, p.borderStrong);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 5.0f));
    if (ImGui::BeginChild(
            "##InlineGitPeekDiff",
            ImVec2(width, panelH),
            ImGuiChildFlags_Borders,
            ImGuiWindowFlags_HorizontalScrollbar)) {
        ImGui::TextColored(p.textPrimary, "Change #%d", activePeekHunk_ + 1);
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::TextColored(p.gitCreated, "+%zu", addedCount);
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::TextColored(p.gitDeleted, "-%zu", removedCount);
        ImGui::SameLine();
        const float closeX = std::max(ImGui::GetCursorPosX() + 10.0f, ImGui::GetWindowWidth() - 62.0f);
        ImGui::SetCursorPosX(closeX);
        if (ImGui::SmallButton("x##ClosePeek") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            activePeekHunk_ = -1;
        }
        ImGui::Separator();

        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float rowW = std::max(ImGui::GetContentRegionAvail().x, width - 20.0f);
        for (std::size_t i = hunk.startLineIndex; i < hunk.endLineIndex && i < gitLiveDiff_.lines.size(); ++i) {
            const auto& line = gitLiveDiff_.lines[i];
            const ImVec2 rowPos = ImGui::GetCursorScreenPos();
            const ImVec2 rowMax(rowPos.x + rowW, rowPos.y + lineH);
            if (line.kind == core::diff::DiffLineKind::Removed) {
                draw->AddRectFilled(rowPos, rowMax, ImGui::GetColorU32(p.diffRemovedBg));
                ImGui::TextColored(p.gitDeleted, "- %4zu | %s", line.oldLineNumber, line.text.c_str());
            } else if (line.kind == core::diff::DiffLineKind::Added) {
                draw->AddRectFilled(rowPos, rowMax, ImGui::GetColorU32(p.diffAddedBg));
                ImGui::TextColored(p.gitCreated, "+ %4zu | %s", line.newLineNumber, line.text.c_str());
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

void CodeEditorWidget::jumpToLine(std::size_t oneBasedLine) {
    if (lines_.empty()) {
        return;
    }
    const std::size_t idx = oneBasedLine > 0
                                ? std::min(oneBasedLine - 1, lines_.size() - 1)
                                : 0;
    cursor_ = Coord{idx, 0};
    selAnchor_ = cursor_;
    ensureCursorVisible_ = true;
}

void CodeEditorWidget::scrollToTopLine(std::size_t oneBasedLine) {
    if (lines_.empty()) {
        return;
    }
    const std::size_t idx = oneBasedLine > 0
                                ? std::min(oneBasedLine - 1, lines_.size() - 1)
                                : 0;
    pendingScrollTopLine_ = idx;
}

core::editor::CursorPosition CodeEditorWidget::cursorPosition() const noexcept {
    return core::editor::CursorPosition{cursor_.line + 1, cursor_.col + 1};
}

std::size_t CodeEditorWidget::firstVisibleLine() const noexcept {
    return lastFirstVisibleLine_ + 1;
}

bool CodeEditorWidget::hasSelection() const noexcept {
    return !(cursor_ == selAnchor_);
}

void CodeEditorWidget::orderedSelection(Coord& start, Coord& end) const noexcept {
    if (cursor_ < selAnchor_) {
        start = cursor_;
        end = selAnchor_;
    } else {
        start = selAnchor_;
        end = cursor_;
    }
}

void CodeEditorWidget::clearSelection() noexcept {
    selAnchor_ = cursor_;
}

CodeEditorWidget::Coord CodeEditorWidget::clampCoord(Coord c) const noexcept {
    if (lines_.empty()) {
        return Coord{0, 0};
    }
    c.line = std::min(c.line, lines_.size() - 1);
    c.col = std::min(c.col, lines_[c.line].size());
    return c;
}

void CodeEditorWidget::deleteSelection() {
    if (!hasSelection()) {
        return;
    }
    Coord start;
    Coord end;
    orderedSelection(start, end);
    if (start.line == end.line) {
        lines_[start.line].erase(start.col, end.col - start.col);
    } else {
        const std::string tail = lines_[end.line].substr(end.col);
        lines_[start.line].erase(start.col);
        lines_[start.line] += tail;
        lines_.erase(
            lines_.begin() + static_cast<std::ptrdiff_t>(start.line + 1),
            lines_.begin() + static_cast<std::ptrdiff_t>(end.line + 1));
    }
    cursor_ = clampCoord(start);
    selAnchor_ = cursor_;
}

std::string CodeEditorWidget::selectedText() const {
    if (!hasSelection()) {
        return {};
    }
    Coord start;
    Coord end;
    orderedSelection(start, end);
    if (start.line == end.line) {
        return lines_[start.line].substr(start.col, end.col - start.col);
    }
    std::ostringstream out;
    out << lines_[start.line].substr(start.col) << '\n';
    for (std::size_t line = start.line + 1; line < end.line; ++line) {
        out << lines_[line] << '\n';
    }
    out << lines_[end.line].substr(0, end.col);
    return out.str();
}

void CodeEditorWidget::insertText(const std::string& str) {
    if (hasSelection()) {
        deleteSelection();
    }
    std::size_t start = 0;
    while (start <= str.size()) {
        const std::size_t nl = str.find('\n', start);
        if (nl == std::string::npos) {
            std::string chunk = str.substr(start);
            if (!chunk.empty() && chunk.back() == '\r') {
                chunk.pop_back();
            }
            lines_[cursor_.line].insert(cursor_.col, chunk);
            cursor_.col += chunk.size();
            break;
        }
        std::string chunk = str.substr(start, nl - start);
        if (!chunk.empty() && chunk.back() == '\r') {
            chunk.pop_back();
        }
        const std::string remainder = lines_[cursor_.line].substr(cursor_.col);
        lines_[cursor_.line].erase(cursor_.col);
        lines_[cursor_.line] += chunk;
        lines_.insert(
            lines_.begin() + static_cast<std::ptrdiff_t>(cursor_.line + 1),
            remainder);
        ++cursor_.line;
        cursor_.col = 0;
        start = nl + 1;
    }
    selAnchor_ = cursor_;
    ensureCursorVisible_ = true;
}

CodeEditorWidget::Coord CodeEditorWidget::screenPosToCoord(
    const ImVec2& mousePos,
    const ImVec2& textOrigin,
    float charWidth,
    float lineHeight) const {
    const float relY = std::max(0.0f, mousePos.y - textOrigin.y);
    const float relX = std::max(0.0f, mousePos.x - textOrigin.x);
    const std::size_t line = std::min(
        static_cast<std::size_t>(relY / lineHeight),
        lines_.empty() ? 0 : lines_.size() - 1);
    const std::size_t col = std::min(
        static_cast<std::size_t>(std::round(relX / std::max(charWidth, 1.0f))),
        lines_[line].size());
    return Coord{line, col};
}

ImVec4 CodeEditorWidget::colorForToken(core::syntax::TokenKind kind) const {
    const auto& p = theme_.palette();
    switch (kind) {
        case core::syntax::TokenKind::Keyword:
            return p.syntaxKeyword;
        case core::syntax::TokenKind::Type:
            return p.syntaxType;
        case core::syntax::TokenKind::String:
            return p.syntaxString;
        case core::syntax::TokenKind::Number:
            return p.syntaxNumber;
        case core::syntax::TokenKind::Comment:
            return p.syntaxComment;
        case core::syntax::TokenKind::Preprocessor:
            return p.syntaxPreprocessor;
        case core::syntax::TokenKind::Function:
            return p.syntaxFunction;
        case core::syntax::TokenKind::Plain:
        default:
            return p.textPrimary;
    }
}

void CodeEditorWidget::rebuildMinimapCache(const std::string& languageId) {
    minimapSpans_.clear();
    minimapSpans_.resize(lines_.size());
    minimapLanguage_ = languageId;
    minimapDirty_ = false;

    const auto& tokenizer = tokenizers_.resolve(languageId);
    constexpr float kCharScale = 0.85f;
    constexpr std::size_t kMaxCols = 96;

    for (std::size_t lineIdx = 0; lineIdx < lines_.size(); ++lineIdx) {
        const std::string& lineText = lines_[lineIdx];
        if (lineText.empty()) {
            continue;
        }
        const auto tokens = tokenizer.tokenizeLine(lineText);
        auto& out = minimapSpans_[lineIdx];

        std::size_t visualCol = 0;
        std::size_t bytePos = 0;
        for (const auto& tok : tokens) {
            if (tok.start >= lineText.size() || tok.length == 0) {
                continue;
            }
            while (bytePos < tok.start && bytePos < lineText.size()) {
                visualCol += (lineText[bytePos] == '\t') ? static_cast<std::size_t>(tabSize_) : 1U;
                ++bytePos;
            }
            if (visualCol >= kMaxCols) {
                break;
            }

            const std::size_t tokEnd = std::min(tok.start + tok.length, lineText.size());
            std::size_t runStartCol = visualCol;
            std::size_t runLen = 0;
            for (std::size_t k = tok.start; k < tokEnd; ++k) {
                const char ch = lineText[k];
                const std::size_t adv = (ch == '\t') ? static_cast<std::size_t>(tabSize_) : 1U;
                if (ch == ' ' || ch == '\t' || ch == '\r') {
                    if (runLen > 0) {
                        out.push_back(MinimapSpan{
                            static_cast<float>(runStartCol) * kCharScale,
                            std::max(1.2f, static_cast<float>(runLen) * kCharScale),
                            tok.kind});
                        runLen = 0;
                    }
                    visualCol += adv;
                    runStartCol = visualCol;
                } else {
                    if (runLen == 0) {
                        runStartCol = visualCol;
                    }
                    if (visualCol < kMaxCols) {
                        runLen += adv;
                    }
                    visualCol += adv;
                }
            }
            bytePos = tokEnd;
            if (runLen > 0) {
                out.push_back(MinimapSpan{
                    static_cast<float>(runStartCol) * kCharScale,
                    std::max(1.2f, static_cast<float>(runLen) * kCharScale),
                    tok.kind});
            }
        }
    }
}

void CodeEditorWidget::renderMinimap(
    const char* id,
    const ImVec2& size,
    float scrollY,
    float maxScrollY,
    float lineHeight,
    float editorWinH) {
    const auto& p = theme_.palette();
    const std::string mmId = std::string(id) + "_Minimap";

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (ImGui::BeginChild(
            mmId.c_str(),
            size,
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const float mapW = std::max(ImGui::GetWindowWidth(), 40.0f);
        const float mapH = std::max(ImGui::GetWindowHeight(), 40.0f);
        ImDrawList* draw = ImGui::GetWindowDrawList();

        draw->AddLine(
            ImVec2(pos.x, pos.y),
            ImVec2(pos.x, pos.y + mapH),
            ImGui::GetColorU32(p.borderSubtle));

        constexpr float kLineStep = 3.0f;
        constexpr float kBarH = 1.8f;
        constexpr float kTopPad = 4.0f;
        constexpr float kLeftPad = 6.0f;

        const std::size_t totalLines = lines_.size();
        const float visibleMapLinesF = std::max(1.0f, (mapH - kTopPad * 2.0f) / kLineStep);
        const float scrollRatio = (maxScrollY > 0.0f) ? std::clamp(scrollY / maxScrollY, 0.0f, 1.0f) : 0.0f;
        const float mapStartLineF = (static_cast<float>(totalLines) > visibleMapLinesF)
                                        ? scrollRatio * (static_cast<float>(totalLines) - visibleMapLinesF)
                                        : 0.0f;

        const std::size_t firstMapLine = static_cast<std::size_t>(std::max(0.0f, std::floor(mapStartLineF)));
        const std::size_t lastMapLine = std::min(
            totalLines,
            firstMapLine + static_cast<std::size_t>(std::ceil(visibleMapLinesF)) + 2);

        const float firstVisibleEditorLine = (lineHeight > 0.0f) ? (scrollY / lineHeight) : 0.0f;
        const float visibleEditorLines = (lineHeight > 0.0f) ? (editorWinH / lineHeight) : 1.0f;
        const float sliderTop = std::clamp(
            pos.y + kTopPad + (firstVisibleEditorLine - mapStartLineF) * kLineStep,
            pos.y,
            pos.y + mapH);
        const float sliderBottom = std::clamp(
            pos.y + kTopPad + (firstVisibleEditorLine + visibleEditorLines - mapStartLineF) * kLineStep,
            sliderTop + 14.0f,
            pos.y + mapH);

        ImVec4 sliderFill = p.activeBg;
        sliderFill.w = 0.55f;
        ImVec4 sliderBorder = p.borderStrong;
        sliderBorder.w = 0.70f;
        draw->AddRectFilled(
            ImVec2(pos.x + 1.0f, sliderTop),
            ImVec2(pos.x + mapW, sliderBottom),
            ImGui::GetColorU32(sliderFill));
        draw->AddRect(
            ImVec2(pos.x + 1.0f, sliderTop),
            ImVec2(pos.x + mapW, sliderBottom),
            ImGui::GetColorU32(sliderBorder));

        const float maxSpanX = pos.x + mapW - 4.0f;
        for (std::size_t i = firstMapLine; i < lastMapLine; ++i) {
            const float y = pos.y + kTopPad + (static_cast<float>(i) - mapStartLineF) * kLineStep;
            if (y + kBarH < pos.y || y > pos.y + mapH) {
                continue;
            }
            if (i == cursor_.line) {
                ImVec4 curBand = p.accent;
                curBand.w = 0.25f;
                draw->AddRectFilled(
                    ImVec2(pos.x + 1.0f, y - 0.5f),
                    ImVec2(pos.x + mapW, y + kBarH + 0.5f),
                    ImGui::GetColorU32(curBand));
            }
            if (i < gutterMarkers_.size() && gutterMarkers_[i].kind != core::diff::LineChangeKind::None) {
                ImVec4 mkCol = p.gitModified;
                if (gutterMarkers_[i].kind == core::diff::LineChangeKind::Added) {
                    mkCol = p.gitCreated;
                } else if (gutterMarkers_[i].kind == core::diff::LineChangeKind::Deleted) {
                    mkCol = p.gitDeleted;
                }
                draw->AddRectFilled(
                    ImVec2(pos.x + 1.5f, y),
                    ImVec2(pos.x + 4.5f, y + kBarH + 0.8f),
                    ImGui::GetColorU32(mkCol));
            }
            if (i < minimapSpans_.size()) {
                for (const auto& sp : minimapSpans_[i]) {
                    const float x0 = pos.x + kLeftPad + sp.xStart;
                    if (x0 >= maxSpanX) {
                        break;
                    }
                    const float x1 = std::min(x0 + sp.width, maxSpanX);
                    ImVec4 col = colorForToken(sp.kind);
                    col.w *= 0.62f;
                    draw->AddRectFilled(
                        ImVec2(x0, y),
                        ImVec2(x1, y + kBarH),
                        ImGui::GetColorU32(col));
                }
            }
        }

        ImGui::InvisibleButton("##MinimapHit", ImVec2(mapW, mapH));
        const bool hovered = ImGui::IsItemHovered();
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            draggingMinimap_ = true;
        }
        if (draggingMinimap_) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                const float mouseY = ImGui::GetIO().MousePos.y;
                const float targetLine = mapStartLineF + (mouseY - pos.y - kTopPad) / kLineStep;
                const float targetScroll = (targetLine - visibleEditorLines * 0.5f) * lineHeight;
                pendingScrollY_ = std::clamp(targetScroll, 0.0f, std::max(0.0f, maxScrollY));
            } else {
                draggingMinimap_ = false;
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

bool CodeEditorWidget::render(const char* id, const std::string& languageId, const ImVec2& size) {
    const auto& p = theme_.palette();
    bool modified = false;

    rebuildGitDiffIfNeeded();

    float peekHeightUsed = 0.0f;
    if (activePeekHunk_ >= 0 && activePeekHunk_ < static_cast<int>(gitLiveDiff_.hunks.size())) {
        if (theme_.codeFont() != nullptr) {
            ImGui::PushFont(theme_.codeFont());
        }
        const float beforeY = ImGui::GetCursorPosY();
        renderPeekDiffPanel(size.x);
        peekHeightUsed = std::max(0.0f, ImGui::GetCursorPosY() - beforeY);
        if (theme_.codeFont() != nullptr) {
            ImGui::PopFont();
        }
    }

    const float remainingH = std::max(size.y - peekHeightUsed, 80.0f);
    const bool renderMinimapPane = showMinimap_ && size.x >= 360.0f;
    const float minimapWidth = renderMinimapPane ? 86.0f : 0.0f;
    const ImVec2 editorSize(std::max(size.x - minimapWidth, 120.0f), remainingH);

    float capturedScrollY = 0.0f;
    float capturedMaxScrollY = 0.0f;
    float capturedLineHeight = 18.0f;
    float capturedWinH = size.y;

    if (theme_.codeFont() != nullptr) {
        ImGui::PushFont(theme_.codeFont());
    }

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.boxBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    if (ImGui::BeginChild(
            id,
            editorSize,
            ImGuiChildFlags_None,
            ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoMove)) {
        if (pendingScrollY_ >= 0.0f) {
            ImGui::SetScrollY(pendingScrollY_);
            pendingScrollY_ = -1.0f;
        }
        const float charWidth = ImGui::CalcTextSize("M").x;
        const float lineHeight = ImGui::GetTextLineHeight() + 4.0f;
        if (pendingScrollTopLine_.has_value()) {
            ImGui::SetScrollY(static_cast<float>(*pendingScrollTopLine_) * lineHeight);
            pendingScrollTopLine_.reset();
        }
        const int digitCount = std::max(3, static_cast<int>(std::to_string(lines_.size()).size()));
        const float gutterWidth = static_cast<float>(digitCount + 2) * charWidth + 14.0f;
        const float textPadLeft = 10.0f;

        std::size_t maxLineChars = 40;
        for (const auto& l : lines_) {
            maxLineChars = std::max(maxLineChars, l.size());
        }

        const float contentW = std::max(
            ImGui::GetWindowWidth(),
            gutterWidth + textPadLeft + static_cast<float>(maxLineChars + 8) * charWidth);
        const float contentH = std::max(
            ImGui::GetWindowHeight(),
            static_cast<float>(lines_.size() + 3) * lineHeight);

        const ImVec2 canvasOrigin = ImGui::GetCursorScreenPos();
        const ImVec2 textOrigin(canvasOrigin.x + gutterWidth + textPadLeft, canvasOrigin.y + 4.0f);

        ImGui::Dummy(ImVec2(contentW, contentH));

        const bool canvasHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
        if (canvasHovered) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
        }

        ImGuiIO& io = ImGui::GetIO();
        const float scrollXPre = ImGui::GetScrollX();
        const float gutterRightPre = canvasOrigin.x + scrollXPre + gutterWidth;
        const bool mouseOverGutter =
            canvasHovered &&
            io.MousePos.x >= (canvasOrigin.x + scrollXPre) &&
            io.MousePos.x <= gutterRightPre + 2.0f;

        if (mouseOverGutter) {
            const float relY = std::max(0.0f, io.MousePos.y - textOrigin.y);
            const std::size_t hoverLine = static_cast<std::size_t>(relY / lineHeight);
            if (hoverLine < gutterMarkers_.size() &&
                gutterMarkers_[hoverLine].kind != core::diff::LineChangeKind::None) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Click to inspect Git change");
            }
        }

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (mouseOverGutter) {
                const float relY = std::max(0.0f, io.MousePos.y - textOrigin.y);
                const std::size_t clickedLine = static_cast<std::size_t>(relY / lineHeight);
                if (clickedLine < gutterMarkers_.size() &&
                    gutterMarkers_[clickedLine].hunkIndex >= 0) {
                    const int hIdx = gutterMarkers_[clickedLine].hunkIndex;
                    activePeekHunk_ = (activePeekHunk_ == hIdx) ? -1 : hIdx;
                    selectingWithMouse_ = false;
                }
            } else if (canvasHovered) {
                focused_ = true;
                lastInteractionTime_ = ImGui::GetTime();
                const Coord clicked = screenPosToCoord(io.MousePos, textOrigin, charWidth, lineHeight);
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    const std::string& lineStr = lines_[clicked.line];
                    std::size_t left = clicked.col;
                    std::size_t right = clicked.col;
                    while (left > 0 && isWordChar(lineStr[left - 1])) {
                        --left;
                    }
                    while (right < lineStr.size() && isWordChar(lineStr[right])) {
                        ++right;
                    }
                    selAnchor_ = Coord{clicked.line, left};
                    cursor_ = Coord{clicked.line, right};
                    selectingWithMouse_ = false;
                } else {
                    cursor_ = clicked;
                    if (!io.KeyShift) {
                        selAnchor_ = cursor_;
                    }
                    selectingWithMouse_ = true;
                }
            } else {
                focused_ = false;
                selectingWithMouse_ = false;
            }
        }

        if (selectingWithMouse_ && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            cursor_ = screenPosToCoord(io.MousePos, textOrigin, charWidth, lineHeight);
            lastInteractionTime_ = ImGui::GetTime();
        } else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            selectingWithMouse_ = false;
        }

        if (focused_) {
            ImGui::SetNextFrameWantCaptureKeyboard(true);
            const bool ctrl = io.KeyCtrl;
            const bool shift = io.KeyShift;

            auto moveCursor = [&](Coord next) {
                cursor_ = clampCoord(next);
                if (!shift) {
                    selAnchor_ = cursor_;
                }
                ensureCursorVisible_ = true;
                lastInteractionTime_ = ImGui::GetTime();
            };

            if (ctrl && ImGui::IsKeyPressed(ImGuiKey_A)) {
                selAnchor_ = Coord{0, 0};
                cursor_ = Coord{lines_.size() - 1, lines_.back().size()};
                lastInteractionTime_ = ImGui::GetTime();
            } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_C)) {
                if (hasSelection()) {
                    ImGui::SetClipboardText(selectedText().c_str());
                }
            } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_X)) {
                if (hasSelection()) {
                    ImGui::SetClipboardText(selectedText().c_str());
                    deleteSelection();
                    modified = true;
                    lastInteractionTime_ = ImGui::GetTime();
                }
            } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_V)) {
                if (const char* clip = ImGui::GetClipboardText(); clip != nullptr && clip[0] != '\0') {
                    insertText(clip);
                    modified = true;
                    lastInteractionTime_ = ImGui::GetTime();
                }
            } else {
                if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) {
                    if (cursor_.col > 0) {
                        moveCursor(Coord{cursor_.line, cursor_.col - 1});
                    } else if (cursor_.line > 0) {
                        moveCursor(Coord{cursor_.line - 1, lines_[cursor_.line - 1].size()});
                    }
                }
                if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {
                    if (cursor_.col < lines_[cursor_.line].size()) {
                        moveCursor(Coord{cursor_.line, cursor_.col + 1});
                    } else if (cursor_.line + 1 < lines_.size()) {
                        moveCursor(Coord{cursor_.line + 1, 0});
                    }
                }
                if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && cursor_.line > 0) {
                    moveCursor(Coord{cursor_.line - 1, cursor_.col});
                }
                if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && cursor_.line + 1 < lines_.size()) {
                    moveCursor(Coord{cursor_.line + 1, cursor_.col});
                }
                if (ImGui::IsKeyPressed(ImGuiKey_Home)) {
                    moveCursor(Coord{cursor_.line, 0});
                }
                if (ImGui::IsKeyPressed(ImGuiKey_End)) {
                    moveCursor(Coord{cursor_.line, lines_[cursor_.line].size()});
                }
                if (ImGui::IsKeyPressed(ImGuiKey_PageUp)) {
                    const std::size_t step = static_cast<std::size_t>(
                        std::max(1.0f, ImGui::GetWindowHeight() / lineHeight));
                    moveCursor(Coord{cursor_.line > step ? cursor_.line - step : 0, cursor_.col});
                }
                if (ImGui::IsKeyPressed(ImGuiKey_PageDown)) {
                    const std::size_t step = static_cast<std::size_t>(
                        std::max(1.0f, ImGui::GetWindowHeight() / lineHeight));
                    moveCursor(Coord{std::min(cursor_.line + step, lines_.size() - 1), cursor_.col});
                }

                if (ImGui::IsKeyPressed(ImGuiKey_Backspace)) {
                    if (hasSelection()) {
                        deleteSelection();
                        modified = true;
                    } else if (cursor_.col > 0) {
                        lines_[cursor_.line].erase(cursor_.col - 1, 1);
                        --cursor_.col;
                        selAnchor_ = cursor_;
                        modified = true;
                    } else if (cursor_.line > 0) {
                        const std::size_t prevLen = lines_[cursor_.line - 1].size();
                        lines_[cursor_.line - 1] += lines_[cursor_.line];
                        lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(cursor_.line));
                        cursor_ = Coord{cursor_.line - 1, prevLen};
                        selAnchor_ = cursor_;
                        modified = true;
                    }
                    ensureCursorVisible_ = true;
                    lastInteractionTime_ = ImGui::GetTime();
                }

                if (ImGui::IsKeyPressed(ImGuiKey_Delete)) {
                    if (hasSelection()) {
                        deleteSelection();
                        modified = true;
                    } else if (cursor_.col < lines_[cursor_.line].size()) {
                        lines_[cursor_.line].erase(cursor_.col, 1);
                        modified = true;
                    } else if (cursor_.line + 1 < lines_.size()) {
                        lines_[cursor_.line] += lines_[cursor_.line + 1];
                        lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(cursor_.line + 1));
                        modified = true;
                    }
                    lastInteractionTime_ = ImGui::GetTime();
                }

                if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) {
                    if (hasSelection()) {
                        deleteSelection();
                    }
                    std::string indent;
                    for (char ch : lines_[cursor_.line]) {
                        if (ch == ' ' || ch == '\t') {
                            indent.push_back(ch);
                        } else {
                            break;
                        }
                    }
                    insertText("\n" + indent);
                    modified = true;
                    lastInteractionTime_ = ImGui::GetTime();
                }

                if (ImGui::IsKeyPressed(ImGuiKey_Tab)) {
                    insertText(std::string(static_cast<std::size_t>(tabSize_), ' '));
                    modified = true;
                    lastInteractionTime_ = ImGui::GetTime();
                }

                if (!ctrl && io.InputQueueCharacters.Size > 0) {
                    std::string typed;
                    for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
                        const unsigned int cp = io.InputQueueCharacters[i];
                        if (cp >= 32 && cp != 127) {
                            appendUtf8(typed, cp);
                        }
                    }
                    if (!typed.empty()) {
                        insertText(typed);
                        modified = true;
                        lastInteractionTime_ = ImGui::GetTime();
                    }
                }
            }
        }

        if (ensureCursorVisible_) {
            const float curY = static_cast<float>(cursor_.line) * lineHeight;
            const float scrollY = ImGui::GetScrollY();
            const float winH = ImGui::GetWindowHeight();
            if (curY < scrollY + lineHeight) {
                ImGui::SetScrollY(std::max(0.0f, curY - lineHeight));
            } else if (curY + lineHeight * 2.0f > scrollY + winH) {
                ImGui::SetScrollY(curY - winH + lineHeight * 3.0f);
            }
            ensureCursorVisible_ = false;
        }

        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float scrollY = ImGui::GetScrollY();
        const float scrollX = ImGui::GetScrollX();
        const float winW = ImGui::GetWindowWidth();
        const float winH = ImGui::GetWindowHeight();

        const float gutterLeft = canvasOrigin.x + scrollX;
        const float gutterRight = gutterLeft + gutterWidth;

        const std::size_t firstLine = static_cast<std::size_t>(std::max(0.0f, scrollY / lineHeight));
        lastFirstVisibleLine_ = lines_.empty() ? 0 : std::min(firstLine, lines_.size() - 1);
        const std::size_t visibleCount = static_cast<std::size_t>(winH / lineHeight) + 2;
        const std::size_t lastLine = std::min(lines_.size(), firstLine + visibleCount);

        Coord selStart;
        Coord selEnd;
        const bool hasSel = hasSelection();
        if (hasSel) {
            orderedSelection(selStart, selEnd);
        }

        const auto& tokenizer = tokenizers_.resolve(languageId);

        for (std::size_t lineIdx = firstLine; lineIdx < lastLine; ++lineIdx) {
            const float rowY = textOrigin.y + static_cast<float>(lineIdx) * lineHeight;

            if (lineIdx == cursor_.line && !hasSel) {
                draw->AddRectFilled(
                    ImVec2(gutterRight + 1.0f, rowY),
                    ImVec2(gutterLeft + winW, rowY + lineHeight),
                    ImGui::GetColorU32(p.editorLineHighlight));
            }

            if (hasSel && lineIdx >= selStart.line && lineIdx <= selEnd.line) {
                const std::size_t sCol = (lineIdx == selStart.line) ? selStart.col : 0;
                const std::size_t eCol = (lineIdx == selEnd.line)
                                             ? selEnd.col
                                             : lines_[lineIdx].size() + 1;
                const float sx = textOrigin.x + static_cast<float>(sCol) * charWidth;
                const float ex = textOrigin.x + static_cast<float>(eCol) * charWidth;
                draw->AddRectFilled(
                    ImVec2(sx, rowY),
                    ImVec2(std::max(ex, sx + charWidth * 0.5f), rowY + lineHeight),
                    ImGui::GetColorU32(p.editorSelection));
            }

            const std::string& lineText = lines_[lineIdx];
            const auto tokens = tokenizer.tokenizeLine(lineText);
            for (const auto& tok : tokens) {
                if (tok.start >= lineText.size() || tok.length == 0) {
                    continue;
                }
                const float tx = textOrigin.x + static_cast<float>(tok.start) * charWidth;
                const char* beginPtr = lineText.data() + tok.start;
                const char* endPtr = beginPtr + std::min(tok.length, lineText.size() - tok.start);
                draw->AddText(
                    ImVec2(tx, rowY + 2.0f),
                    ImGui::GetColorU32(colorForToken(tok.kind)),
                    beginPtr,
                    endPtr);
            }
        }

        if (focused_) {
            const double elapsed = ImGui::GetTime() - lastInteractionTime_;
            const bool blinkOn = elapsed < 0.5 || std::fmod(elapsed, 1.0) < 0.55;
            if (blinkOn) {
                const float cx = textOrigin.x + static_cast<float>(cursor_.col) * charWidth;
                const float cy = textOrigin.y + static_cast<float>(cursor_.line) * lineHeight;
                draw->AddRectFilled(
                    ImVec2(cx, cy + 1.0f),
                    ImVec2(cx + 1.8f, cy + lineHeight - 1.0f),
                    ImGui::GetColorU32(p.textPrimary));
            }
        }

        draw->AddRectFilled(
            ImVec2(gutterLeft, canvasOrigin.y + scrollY),
            ImVec2(gutterRight, canvasOrigin.y + scrollY + winH),
            ImGui::GetColorU32(p.headerBg));
        draw->AddLine(
            ImVec2(gutterRight, canvasOrigin.y + scrollY),
            ImVec2(gutterRight, canvasOrigin.y + scrollY + winH),
            ImGui::GetColorU32(p.borderSubtle));

        for (std::size_t lineIdx = firstLine; lineIdx < lastLine; ++lineIdx) {
            const float rowY = textOrigin.y + static_cast<float>(lineIdx) * lineHeight;
            char lineNumBuf[24];
            std::snprintf(lineNumBuf, sizeof(lineNumBuf), "%zu", lineIdx + 1);
            const ImVec2 numSize = ImGui::CalcTextSize(lineNumBuf);
            draw->AddText(
                ImVec2(gutterRight - numSize.x - 12.0f, rowY + 2.0f),
                ImGui::GetColorU32(lineIdx == cursor_.line ? p.textPrimary : p.textMuted),
                lineNumBuf);

            if (lineIdx < gutterMarkers_.size()) {
                const auto& mk = gutterMarkers_[lineIdx];
                if (mk.kind == core::diff::LineChangeKind::Added) {
                    draw->AddRectFilled(
                        ImVec2(gutterRight - 4.0f, rowY),
                        ImVec2(gutterRight - 0.5f, rowY + lineHeight),
                        ImGui::GetColorU32(p.gitCreated));
                } else if (mk.kind == core::diff::LineChangeKind::Modified) {
                    draw->AddRectFilled(
                        ImVec2(gutterRight - 4.0f, rowY),
                        ImVec2(gutterRight - 0.5f, rowY + lineHeight),
                        ImGui::GetColorU32(p.gitModified));
                } else if (mk.kind == core::diff::LineChangeKind::Deleted) {
                    draw->AddTriangleFilled(
                        ImVec2(gutterRight - 6.0f, rowY),
                        ImVec2(gutterRight, rowY + 3.5f),
                        ImVec2(gutterRight - 6.0f, rowY + 7.0f),
                        ImGui::GetColorU32(p.gitDeleted));
                }
            }
        }

        capturedScrollY = ImGui::GetScrollY();
        capturedMaxScrollY = ImGui::GetScrollMaxY();
        capturedLineHeight = lineHeight;
        capturedWinH = winH;
    }
    ImGui::EndChild();

    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (theme_.codeFont() != nullptr) {
        ImGui::PopFont();
    }

    if (modified) {
        minimapDirty_ = true;
        gitDiffDirty_ = true;
    }

    if (renderMinimapPane) {
        if (minimapDirty_ || minimapLanguage_ != languageId) {
            rebuildMinimapCache(languageId);
        }
        ImGui::SameLine(0.0f, 0.0f);
        renderMinimap(
            id,
            ImVec2(minimapWidth, remainingH),
            capturedScrollY,
            capturedMaxScrollY,
            capturedLineHeight,
            capturedWinH);
    }

    return modified;
}

}
