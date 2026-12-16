#include "synapse/ui/views/CodeEditorView.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace synapse::ui::views {

namespace {

std::string formatBreadcrumbs(
    const std::filesystem::path& workspaceRoot,
    const std::filesystem::path& filePath) {
    std::error_code ec;
    const auto rel = workspaceRoot.empty()
                         ? filePath
                         : std::filesystem::relative(filePath, workspaceRoot, ec);
    const auto displayPath = ec ? filePath : rel;
    std::string out;
    bool first = true;
    for (const auto& part : displayPath) {
        if (!first) {
            out += "  /  ";
        }
        out += part.string();
        first = false;
    }
    return out;
}

}

CodeEditorView::CodeEditorView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    core::diff::AgentChangeReviewService& reviewService,
    const core::syntax::SyntaxTokenizerRegistry& tokenizers,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    std::function<void()> onFileModified,
    const core::filesystem::IFileSystem* fileSystem,
    const core::git::IGitService* gitService)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      reviewService_(reviewService),
      tokenizers_(tokenizers),
      boxes_(boxes),
      theme_(theme),
      onFileModified_(std::move(onFileModified)),
      fileSystem_(fileSystem),
      gitService_(gitService),
      codeWidget_(tokenizers, theme) {}

void CodeEditorView::openGitDiff(
    const std::string& relativePath,
    const std::filesystem::path& absolutePath,
    core::git::GitFileState state,
    std::size_t focusOneBasedLine) {
    gitDiffRelPath_ = relativePath;
    gitDiffAbsPath_ = absolutePath;
    gitDiffState_ = state;
    gitDiffOpen_ = true;
    gitDiffDirty_ = true;
    gitDiffPendingScrollLine_ = focusOneBasedLine;
    gitDiffLastTopNewLine_ = focusOneBasedLine;
    recomputeGitDiff();
}

void CodeEditorView::closeGitDiff() {
    if (gitDiffOpen_ && gitDiffLastTopNewLine_ > 0) {
        const auto* active = editor_.activeDocument();
        if (active != nullptr && active->path() == gitDiffAbsPath_) {
            codeWidget_.scrollToTopLine(gitDiffLastTopNewLine_);
        }
    }
    gitDiffOpen_ = false;
    gitDiffDirty_ = false;
    gitDiffPendingScrollLine_ = 0;
}

void CodeEditorView::invalidateGitDiff() {
    gitBaseDirty_ = true;
    if (gitDiffOpen_) {
        gitDiffDirty_ = true;
    }
}

void CodeEditorView::syncEditorGitBase(const core::editor::Document& doc) {
    const std::string docPath = doc.path().generic_string();
    if (!gitBaseDirty_ && syncedGitBasePath_ == docPath) {
        return;
    }
    syncedGitBasePath_ = docPath;
    gitBaseDirty_ = false;

    if (gitService_ == nullptr || !gitService_->summary().isRepo) {
        codeWidget_.setGitBaseContent(std::nullopt, false);
        return;
    }

    const auto state = gitService_->fileState(doc.path());
    if (state == core::git::GitFileState::Created) {
        codeWidget_.setGitBaseContent(std::nullopt, true);
        return;
    }

    std::error_code ec;
    const auto rel = std::filesystem::relative(doc.path(), gitService_->summary().repoRoot, ec);
    if (ec || rel.empty() || rel.generic_string().rfind("..", 0) == 0) {
        codeWidget_.setGitBaseContent(std::nullopt, false);
        return;
    }

    const auto headContent = gitService_->fileContentAtHead(workspace_.rootPath(), rel.generic_string());
    if (headContent.has_value()) {
        codeWidget_.setGitBaseContent(*headContent, false);
    } else {
        codeWidget_.setGitBaseContent(std::nullopt, state == core::git::GitFileState::Created);
    }
}

void CodeEditorView::recomputeGitDiff() {
    gitDiffDirty_ = false;
    gitDiffAdded_ = 0;
    gitDiffRemoved_ = 0;

    std::string oldText;
    if (gitService_ != nullptr && gitDiffState_ != core::git::GitFileState::Created) {
        oldText = gitService_->fileContentAtHead(workspace_.rootPath(), gitDiffRelPath_).value_or("");
    }
    std::string newText;
    if (gitDiffState_ != core::git::GitFileState::Deleted) {
        const auto* active = editor_.activeDocument();
        if (active != nullptr && active->path() == gitDiffAbsPath_) {
            newText = active->content();
        } else if (fileSystem_ != nullptr) {
            newText = fileSystem_->readText(gitDiffAbsPath_).value_or("");
        }
    }

    gitDiffDoc_ = core::diff::LineDiffEngine::compute(oldText, newText);
    for (const auto& line : gitDiffDoc_.lines) {
        if (line.kind == core::diff::DiffLineKind::Added) {
            ++gitDiffAdded_;
        } else if (line.kind == core::diff::DiffLineKind::Removed) {
            ++gitDiffRemoved_;
        }
    }
}

void CodeEditorView::renderGitDiffViewer() {
    if (gitDiffDirty_) {
        recomputeGitDiff();
    }
    const auto& p = theme_.palette();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    if (ImGui::BeginChild(
            "##GitDiffTopBar",
            ImVec2(0.0f, 30.0f),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 bPos = ImGui::GetWindowPos();
        const float bw = ImGui::GetWindowWidth();
        const ImVec4 accentCol =
            gitDiffState_ == core::git::GitFileState::Deleted
                ? p.gitDeleted
                : (gitDiffState_ == core::git::GitFileState::Created ? p.gitCreated : p.gitModified);
        draw->AddRectFilled(bPos, ImVec2(bPos.x + 3.0f, bPos.y + 30.0f), ImGui::GetColorU32(accentCol));
        draw->AddLine(
            ImVec2(bPos.x, bPos.y + 29.0f),
            ImVec2(bPos.x + bw, bPos.y + 29.0f),
            ImGui::GetColorU32(p.borderSubtle));

        ImGui::SetCursorPos(ImVec2(12.0f, 6.0f));
        ImGui::TextColored(p.textPrimary, "%s", gitDiffRelPath_.c_str());
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::TextColored(p.textMuted, "(%s)", i18n_.translate("git.old_vs_new").c_str());
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::TextColored(p.gitCreated, "+%zu", gitDiffAdded_);
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::TextColored(p.gitDeleted, "-%zu", gitDiffRemoved_);

        const std::string refreshLbl = i18n_.translate("git.refresh");
        const std::string closeLbl = i18n_.translate("git.close_diff");
        const float refreshW = ImGui::CalcTextSize(refreshLbl.c_str()).x + 18.0f;
        const float closeW = ImGui::CalcTextSize(closeLbl.c_str()).x + 18.0f;
        const float rightBtnsW = refreshW + closeW + 14.0f;
        ImGui::SameLine();
        ImGui::SetCursorPos(ImVec2(std::max(ImGui::GetCursorPosX() + 8.0f, bw - rightBtnsW), 4.0f));
        if (boxes_.boxButton(refreshLbl + "##GitDiffRef", ImVec2(refreshW, 22.0f))) {
            recomputeGitDiff();
        }
        ImGui::SameLine(0.0f, 4.0f);
        if (boxes_.boxButton(closeLbl + "##GitDiffClose", ImVec2(closeW, 22.0f), true)) {
            closeGitDiff();
            ImGui::EndChild();
            ImGui::PopStyleColor();
            return;
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (theme_.codeFont() != nullptr) {
        ImGui::PushFont(theme_.codeFont());
    }
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.boxBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 4.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));

    if (ImGui::BeginChild(
            "##GitDiffScroll",
            ImGui::GetContentRegionAvail(),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_HorizontalScrollbar)) {
        const float charWidth = ImGui::CalcTextSize("M").x;
        const float lineHeight = ImGui::GetTextLineHeight() + 4.0f;
        const float hBarH = 22.0f;
        const float gutterW = charWidth * 10.5f + 16.0f;
        const float canvasW = std::max(ImGui::GetWindowWidth(), 400.0f);
        const std::string langId = core::editor::Document::detectLanguageId(gitDiffAbsPath_);
        const auto& tokenizer = tokenizers_.resolve(langId);

        if (gitDiffPendingScrollLine_ > 0 && !gitDiffDoc_.lines.empty()) {
            float targetY = 0.0f;
            float accumY = 0.0f;
            int scanHunk = -1;
            bool foundTarget = false;
            for (const auto& line : gitDiffDoc_.lines) {
                if (line.hunkIndex >= 0 && line.hunkIndex != scanHunk) {
                    scanHunk = line.hunkIndex;
                    accumY += hBarH;
                }
                if (line.newLineNumber >= gitDiffPendingScrollLine_) {
                    targetY = accumY;
                    foundTarget = true;
                    break;
                }
                accumY += lineHeight;
            }
            if (!foundTarget) {
                targetY = std::max(0.0f, accumY - lineHeight);
            }
            ImGui::SetScrollY(targetY);
            gitDiffPendingScrollLine_ = 0;
        }

        if (gitDiffDoc_.lines.empty()) {
            ImGui::SetCursorPos(ImVec2(14.0f, 12.0f));
            ImGui::TextColored(p.textMuted, "%s", i18n_.translate("git.no_diff_changes").c_str());
        }

        const float currentScrollY = ImGui::GetScrollY();
        float rowOffsetY = 0.0f;
        bool capturedTopLine = false;
        int lastHunk = -1;
        for (std::size_t i = 0; i < gitDiffDoc_.lines.size(); ++i) {
            const auto& line = gitDiffDoc_.lines[i];
            if (line.hunkIndex >= 0 && line.hunkIndex != lastHunk) {
                lastHunk = line.hunkIndex;
                const ImVec2 hPos = ImGui::GetCursorScreenPos();
                ImDrawList* draw = ImGui::GetWindowDrawList();
                draw->AddRectFilled(hPos, ImVec2(hPos.x + canvasW, hPos.y + hBarH), ImGui::GetColorU32(p.headerBg));
                draw->AddLine(ImVec2(hPos.x, hPos.y), ImVec2(hPos.x + canvasW, hPos.y), ImGui::GetColorU32(p.borderSubtle));
                draw->AddLine(ImVec2(hPos.x, hPos.y + hBarH - 1.0f), ImVec2(hPos.x + canvasW, hPos.y + hBarH - 1.0f), ImGui::GetColorU32(p.borderSubtle));
                const std::string hLbl = i18n_.translate("review.hunk") + " #" + std::to_string(line.hunkIndex + 1);
                draw->AddText(ImVec2(hPos.x + 12.0f, hPos.y + 3.0f), ImGui::GetColorU32(p.textSecondary), hLbl.c_str());
                ImGui::Dummy(ImVec2(canvasW, hBarH));
                rowOffsetY += hBarH;
            }
            if (!capturedTopLine && rowOffsetY + lineHeight >= currentScrollY && line.newLineNumber > 0) {
                gitDiffLastTopNewLine_ = line.newLineNumber;
                capturedTopLine = true;
            }
            rowOffsetY += lineHeight;

            const ImVec2 rowPos = ImGui::GetCursorScreenPos();
            const float rowW = std::max(canvasW, gutterW + static_cast<float>(line.text.size()) * charWidth + 48.0f);
            const ImVec2 rowMax(rowPos.x + rowW, rowPos.y + lineHeight);
            ImDrawList* draw = ImGui::GetWindowDrawList();

            if (line.kind == core::diff::DiffLineKind::Removed) {
                draw->AddRectFilled(rowPos, rowMax, ImGui::GetColorU32(p.diffRemovedBg));
            } else if (line.kind == core::diff::DiffLineKind::Added) {
                draw->AddRectFilled(rowPos, rowMax, ImGui::GetColorU32(p.diffAddedBg));
            }

            draw->AddLine(
                ImVec2(rowPos.x + gutterW, rowPos.y),
                ImVec2(rowPos.x + gutterW, rowMax.y),
                ImGui::GetColorU32(p.borderSubtle));

            char numBuf[64];
            const char marker = line.kind == core::diff::DiffLineKind::Removed
                                    ? '-'
                                    : (line.kind == core::diff::DiffLineKind::Added ? '+' : ' ');
            if (line.oldLineNumber > 0 && line.newLineNumber > 0) {
                std::snprintf(numBuf, sizeof(numBuf), "%4zu %4zu %c", line.oldLineNumber, line.newLineNumber, marker);
            } else if (line.oldLineNumber > 0) {
                std::snprintf(numBuf, sizeof(numBuf), "%4zu      %c", line.oldLineNumber, marker);
            } else {
                std::snprintf(numBuf, sizeof(numBuf), "     %4zu %c", line.newLineNumber, marker);
            }

            const ImVec4 numCol = line.kind == core::diff::DiffLineKind::Removed
                                      ? p.gitDeleted
                                      : (line.kind == core::diff::DiffLineKind::Added ? p.gitCreated : p.textMuted);
            const float textY = rowPos.y + 2.0f;
            draw->AddText(ImVec2(rowPos.x + 8.0f, textY), ImGui::GetColorU32(numCol), numBuf);

            float textX = rowPos.x + gutterW + 10.0f;
            const auto tokens = tokenizer.tokenizeLine(line.text);
            if (tokens.empty() && !line.text.empty()) {
                draw->AddText(ImVec2(textX, textY), ImGui::GetColorU32(p.textPrimary), line.text.c_str());
            } else {
                for (const auto& tok : tokens) {
                    const std::string slice = line.text.substr(tok.start, tok.length);
                    draw->AddText(ImVec2(textX, textY), ImGui::GetColorU32(colorForToken(tok.kind)), slice.c_str());
                    textX += ImGui::CalcTextSize(slice.c_str()).x;
                }
            }
            ImGui::Dummy(ImVec2(rowW, lineHeight));
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    if (theme_.codeFont() != nullptr) {
        ImGui::PopFont();
    }
}

void CodeEditorView::setShowMinimap(bool show) noexcept {
    codeWidget_.setShowMinimap(show);
}

void CodeEditorView::jumpToLine(std::size_t oneBasedLine) {
    codeWidget_.jumpToLine(oneBasedLine);
}

core::editor::CursorPosition CodeEditorView::cursorPosition() const noexcept {
    return codeWidget_.cursorPosition();
}

ImVec4 CodeEditorView::colorForToken(core::syntax::TokenKind kind) const {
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

void CodeEditorView::renderInlineAgentReview(
    const core::editor::Document& doc,
    const core::diff::PendingFileReview& review) {
    const auto& p = theme_.palette();
    const auto docPath = doc.path();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    if (ImGui::BeginChild(
            "##AgentReviewBar",
            ImVec2(0.0f, 30.0f),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 bPos = ImGui::GetWindowPos();
        const float bw = ImGui::GetWindowWidth();
        draw->AddRectFilled(bPos, ImVec2(bPos.x + 3.0f, bPos.y + 30.0f), ImGui::GetColorU32(p.agentPending));
        draw->AddLine(
            ImVec2(bPos.x, bPos.y + 29.0f),
            ImVec2(bPos.x + bw, bPos.y + 29.0f),
            ImGui::GetColorU32(p.borderSubtle));

        ImGui::SetCursorPos(ImVec2(12.0f, 6.0f));
        const std::string summary = i18n_.format("review.banner", {
            {"hunks", std::to_string(review.diff.hunks.size())},
        });
        ImGui::TextColored(p.agentPending, "%s", summary.c_str());

        const std::string applyLbl = i18n_.translate("review.apply_partial");
        const std::string acceptLbl = i18n_.translate("review.accept_all");
        const std::string rejectLbl = i18n_.translate("review.reject_all");
        const float applyW = ImGui::CalcTextSize(applyLbl.c_str()).x + 18.0f;
        const float acceptW = ImGui::CalcTextSize(acceptLbl.c_str()).x + 18.0f;
        const float rejectW = ImGui::CalcTextSize(rejectLbl.c_str()).x + 18.0f;
        const float totalBtnsW = applyW + acceptW + rejectW + 16.0f;

        ImGui::SameLine();
        ImGui::SetCursorPos(ImVec2(std::max(ImGui::GetCursorPosX() + 8.0f, bw - totalBtnsW), 4.0f));

        if (boxes_.boxButton(applyLbl + "##RevApply", ImVec2(applyW, 22.0f), true)) {
            if (reviewService_.applyReview(docPath) && onFileModified_) {
                onFileModified_();
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
            return;
        }
        ImGui::SameLine(0.0f, 4.0f);
        if (boxes_.boxButton(acceptLbl + "##RevAcceptAll", ImVec2(acceptW, 22.0f), false)) {
            if (reviewService_.acceptAll(docPath) && onFileModified_) {
                onFileModified_();
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
            return;
        }
        ImGui::SameLine(0.0f, 4.0f);
        if (boxes_.boxButton(rejectLbl + "##RevRejectAll", ImVec2(rejectW, 22.0f), false)) {
            if (reviewService_.rejectAll(docPath) && onFileModified_) {
                onFileModified_();
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
            return;
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (theme_.codeFont() != nullptr) {
        ImGui::PushFont(theme_.codeFont());
    }

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.boxBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 4.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));

    if (ImGui::BeginChild(
            "##AgentDiffScroll",
            ImGui::GetContentRegionAvail(),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_HorizontalScrollbar)) {
        const float charWidth = ImGui::CalcTextSize("M").x;
        const float lineHeight = ImGui::GetTextLineHeight() + 4.0f;
        const float gutterW = charWidth * 10.5f + 16.0f;
        const float canvasW = std::max(ImGui::GetWindowWidth(), 400.0f);
        const auto& tokenizer = tokenizers_.resolve(doc.languageId());

        int currentHunkHeaderDrawn = -1;
        std::optional<std::size_t> toggleLineIdx;
        std::optional<std::size_t> acceptHunkIdx;
        std::optional<std::size_t> rejectHunkIdx;

        for (std::size_t i = 0; i < review.diff.lines.size(); ++i) {
            const auto& line = review.diff.lines[i];

            if (line.hunkIndex >= 0 && line.hunkIndex != currentHunkHeaderDrawn) {
                currentHunkHeaderDrawn = line.hunkIndex;
                const std::size_t hIdx = static_cast<std::size_t>(line.hunkIndex);
                const ImVec2 hPos = ImGui::GetCursorScreenPos();
                const float hBarH = 24.0f;
                ImDrawList* draw = ImGui::GetWindowDrawList();
                draw->AddRectFilled(hPos, ImVec2(hPos.x + canvasW, hPos.y + hBarH), ImGui::GetColorU32(p.headerBg));
                draw->AddLine(
                    ImVec2(hPos.x, hPos.y),
                    ImVec2(hPos.x + canvasW, hPos.y),
                    ImGui::GetColorU32(p.borderSubtle));
                draw->AddLine(
                    ImVec2(hPos.x, hPos.y + hBarH - 1.0f),
                    ImVec2(hPos.x + canvasW, hPos.y + hBarH - 1.0f),
                    ImGui::GetColorU32(p.borderSubtle));

                ImGui::SetCursorPosX(12.0f);
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3.0f);
                ImGui::TextColored(
                    p.textSecondary,
                    "%s #%zu",
                    i18n_.translate("review.hunk").c_str(),
                    hIdx + 1);
                ImGui::SameLine(0.0f, 12.0f);
                if (boxes_.boxButton(
                        i18n_.translate("review.accept_hunk") + "##AccH_" + std::to_string(hIdx),
                        ImVec2(0.0f, 18.0f),
                        false)) {
                    acceptHunkIdx = hIdx;
                }
                ImGui::SameLine(0.0f, 4.0f);
                if (boxes_.boxButton(
                        i18n_.translate("review.reject_hunk") + "##RejH_" + std::to_string(hIdx),
                        ImVec2(0.0f, 18.0f),
                        false)) {
                    rejectHunkIdx = hIdx;
                }
                ImGui::SetCursorScreenPos(ImVec2(hPos.x, hPos.y + hBarH));
            }

            const ImVec2 rowPos = ImGui::GetCursorScreenPos();
            const float rowW = std::max(
                canvasW,
                gutterW + static_cast<float>(line.text.size() + 14) * charWidth);

            bool clicked = false;
            bool hovered = false;
            if (line.kind != core::diff::DiffLineKind::Context) {
                clicked = ImGui::InvisibleButton(("##dline_" + std::to_string(i)).c_str(), ImVec2(rowW, lineHeight));
                hovered = ImGui::IsItemHovered();
                if (clicked) {
                    toggleLineIdx = i;
                }
            } else {
                ImGui::Dummy(ImVec2(rowW, lineHeight));
            }

            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImVec2 rowMax(rowPos.x + rowW, rowPos.y + lineHeight);

            if (line.kind == core::diff::DiffLineKind::Removed) {
                const ImVec4 bg = line.included ? p.diffRemovedKeepBg : p.diffRemovedBg;
                draw->AddRectFilled(rowPos, rowMax, ImGui::GetColorU32(bg));
                draw->AddRectFilled(
                    rowPos,
                    ImVec2(rowPos.x + 3.0f, rowMax.y),
                    ImGui::GetColorU32(p.gitDeleted));
            } else if (line.kind == core::diff::DiffLineKind::Added) {
                const ImVec4 bg = line.included ? p.diffAddedBg : p.diffStruckBg;
                draw->AddRectFilled(rowPos, rowMax, ImGui::GetColorU32(bg));
                draw->AddRectFilled(
                    rowPos,
                    ImVec2(rowPos.x + 3.0f, rowMax.y),
                    ImGui::GetColorU32(line.included ? p.gitCreated : p.textMuted));
            }

            if (hovered) {
                draw->AddRect(rowPos, rowMax, ImGui::GetColorU32(p.borderStrong));
            }

            draw->AddLine(
                ImVec2(rowPos.x + gutterW, rowPos.y),
                ImVec2(rowPos.x + gutterW, rowMax.y),
                ImGui::GetColorU32(p.borderSubtle));

            char numBuf[64];
            const char marker = line.kind == core::diff::DiffLineKind::Removed
                                    ? '-'
                                    : (line.kind == core::diff::DiffLineKind::Added ? '+' : ' ');
            if (line.oldLineNumber > 0 && line.newLineNumber > 0) {
                std::snprintf(numBuf, sizeof(numBuf), "%4zu %4zu %c", line.oldLineNumber, line.newLineNumber, marker);
            } else if (line.oldLineNumber > 0) {
                std::snprintf(numBuf, sizeof(numBuf), "%4zu      %c", line.oldLineNumber, marker);
            } else {
                std::snprintf(numBuf, sizeof(numBuf), "     %4zu %c", line.newLineNumber, marker);
            }

            const ImVec4 numColor =
                line.kind == core::diff::DiffLineKind::Removed
                    ? p.gitDeleted
                    : (line.kind == core::diff::DiffLineKind::Added
                           ? (line.included ? p.gitCreated : p.textMuted)
                           : p.textMuted);
            draw->AddText(ImVec2(rowPos.x + 6.0f, rowPos.y + 2.0f), ImGui::GetColorU32(numColor), numBuf);

            const float textX = rowPos.x + gutterW + 10.0f;
            const bool struckOut = !line.included;

            if (line.kind == core::diff::DiffLineKind::Removed) {
                const ImVec4 textCol = line.included ? p.textPrimary : p.gitDeleted;
                draw->AddText(ImVec2(textX, rowPos.y + 2.0f), ImGui::GetColorU32(textCol), line.text.c_str());
            } else if (struckOut) {
                draw->AddText(ImVec2(textX, rowPos.y + 2.0f), ImGui::GetColorU32(p.textMuted), line.text.c_str());
            } else {
                const auto tokens = tokenizer.tokenizeLine(line.text);
                for (const auto& tok : tokens) {
                    if (tok.start >= line.text.size() || tok.length == 0) {
                        continue;
                    }
                    const float tx = textX + static_cast<float>(tok.start) * charWidth;
                    const char* beginPtr = line.text.data() + tok.start;
                    const char* endPtr = beginPtr + std::min(tok.length, line.text.size() - tok.start);
                    draw->AddText(
                        ImVec2(tx, rowPos.y + 2.0f),
                        ImGui::GetColorU32(colorForToken(tok.kind)),
                        beginPtr,
                        endPtr);
                }
            }

            if (struckOut && line.kind == core::diff::DiffLineKind::Added && !line.text.empty()) {
                const float strikeY = rowPos.y + lineHeight * 0.5f;
                const float strikeEnd = textX + static_cast<float>(line.text.size()) * charWidth;
                draw->AddLine(
                    ImVec2(textX, strikeY),
                    ImVec2(strikeEnd, strikeY),
                    ImGui::GetColorU32(p.gitDeleted),
                    1.4f);
            }

            if (line.kind == core::diff::DiffLineKind::Removed && line.included) {
                const std::string keepTag = i18n_.translate("review.kept_tag");
                const ImVec2 tagSz = ImGui::CalcTextSize(keepTag.c_str());
                draw->AddText(
                    ImVec2(rowPos.x + canvasW - tagSz.x - 14.0f, rowPos.y + 2.0f),
                    ImGui::GetColorU32(p.gitDeleted),
                    keepTag.c_str());
            } else if (line.kind == core::diff::DiffLineKind::Added && !line.included) {
                const std::string skipTag = i18n_.translate("review.struck_tag");
                const ImVec2 tagSz = ImGui::CalcTextSize(skipTag.c_str());
                draw->AddText(
                    ImVec2(rowPos.x + canvasW - tagSz.x - 14.0f, rowPos.y + 2.0f),
                    ImGui::GetColorU32(p.textMuted),
                    skipTag.c_str());
            }
        }

        if (toggleLineIdx.has_value()) {
            reviewService_.toggleLine(docPath, *toggleLineIdx);
        }
        if (acceptHunkIdx.has_value()) {
            if (reviewService_.acceptHunk(docPath, *acceptHunkIdx) && onFileModified_) {
                onFileModified_();
            }
        } else if (rejectHunkIdx.has_value()) {
            if (reviewService_.rejectHunk(docPath, *rejectHunkIdx) && onFileModified_) {
                onFileModified_();
            }
        }
    }
    ImGui::EndChild();

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    if (theme_.codeFont() != nullptr) {
        ImGui::PopFont();
    }
}

void CodeEditorView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##CodeEditorBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const auto& p = theme_.palette();
    const auto& tabs = editor_.tabs();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    if (ImGui::BeginChild(
            "##EditorTabStrip",
            ImVec2(0.0f, 28.0f),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 stripPos = ImGui::GetWindowPos();
        const float stripW = ImGui::GetWindowWidth();
        draw->AddLine(
            ImVec2(stripPos.x, stripPos.y + 27.0f),
            ImVec2(stripPos.x + stripW, stripPos.y + 27.0f),
            ImGui::GetColorU32(p.borderSubtle));

        std::optional<std::size_t> tabToClose;
        for (std::size_t i = 0; i < tabs.size(); ++i) {
            const bool isActive = editor_.activeIndex().has_value() && *editor_.activeIndex() == i;
            const bool pendingAgent = reviewService_.hasPendingReview(tabs[i].document->path());
            bool closeRequested = false;
            if (boxes_.boxTab(
                    "##tab_" + std::to_string(i),
                    tabs[i].document->displayName(),
                    isActive,
                    tabs[i].document->isDirty(),
                    &closeRequested,
                    pendingAgent)) {
                editor_.setActiveTab(i);
                gitDiffOpen_ = false;
            }
            if (closeRequested) {
                tabToClose = i;
            }
            if (i + 1 < tabs.size()) {
                ImGui::SameLine(0.0f, 0.0f);
            }
        }
        if (tabToClose.has_value()) {
            editor_.closeTab(*tabToClose);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    if (gitDiffOpen_) {
        renderGitDiffViewer();
        boxes_.endBox();
        return;
    }

    const auto* activeDoc = editor_.activeDocument();
    if (activeDoc == nullptr) {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const std::string title = i18n_.translate("editor.empty_title");
        const std::string hint = i18n_.translate("editor.empty_hint");
        const ImVec2 titleSz = ImGui::CalcTextSize(title.c_str());
        const ImVec2 hintSz = ImGui::CalcTextSize(hint.c_str());
        ImGui::SetCursorPos(ImVec2(
            std::max(16.0f, (avail.x - titleSz.x) * 0.5f),
            std::max(40.0f, avail.y * 0.42f)));
        ImGui::TextColored(p.textSecondary, "%s", title.c_str());
        ImGui::SetCursorPos(ImVec2(
            std::max(16.0f, (avail.x - hintSz.x) * 0.5f),
            ImGui::GetCursorPosY() + 4.0f));
        ImGui::TextColored(p.textMuted, "%s", hint.c_str());
        boxes_.endBox();
        return;
    }

    const std::string breadcrumb = formatBreadcrumbs(workspace_.rootPath(), activeDoc->path());
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.boxBg);
    if (ImGui::BeginChild(
            "##BreadcrumbBar",
            ImVec2(0.0f, 22.0f),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 bPos = ImGui::GetWindowPos();
        const float bw = ImGui::GetWindowWidth();
        draw->AddLine(
            ImVec2(bPos.x, bPos.y + 21.0f),
            ImVec2(bPos.x + bw, bPos.y + 21.0f),
            ImGui::GetColorU32(p.borderSubtle));
        ImGui::SetCursorPos(ImVec2(12.0f, 3.0f));
        ImGui::TextColored(p.textMuted, "%s", breadcrumb.c_str());

        if (gitService_ != nullptr && gitService_->summary().isRepo) {
            const auto gitState = gitService_->fileState(activeDoc->path());
            if (gitState != core::git::GitFileState::Unmodified) {
                const std::string diffLbl = i18n_.translate("git.view_diff");
                const float btnW = ImGui::CalcTextSize(diffLbl.c_str()).x + 16.0f;
                ImGui::SameLine();
                ImGui::SetCursorPos(ImVec2(std::max(ImGui::GetCursorPosX() + 8.0f, bw - btnW - 6.0f), 1.0f));
                if (boxes_.boxButton(diffLbl + "##BreadcrumbGitDiff", ImVec2(btnW, 19.0f), true)) {
                    std::error_code ec;
                    const auto rel = std::filesystem::relative(
                        activeDoc->path(), gitService_->summary().repoRoot, ec);
                    const std::string relStr = ec ? activeDoc->path().filename().string() : rel.generic_string();
                    openGitDiff(relStr, activeDoc->path(), gitState, codeWidget_.firstVisibleLine());
                }
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (const auto* pending = reviewService_.getReview(activeDoc->path()); pending != nullptr) {
        renderInlineAgentReview(*activeDoc, *pending);
        boxes_.endBox();
        return;
    }

    const std::string docPath = activeDoc->path().generic_string();
    if (syncedPath_ != docPath || syncedContent_ != activeDoc->content()) {
        syncedPath_ = docPath;
        syncedContent_ = activeDoc->content();
        codeWidget_.setText(syncedContent_);
    }
    syncEditorGitBase(*activeDoc);
    codeWidget_.setTabSize(workspace_.config().tabSize);

    const ImVec2 editorAvail = ImGui::GetContentRegionAvail();
    if (codeWidget_.render("##CodeCanvas", activeDoc->languageId(), editorAvail)) {
        syncedContent_ = codeWidget_.text();
        editor_.applyEdit(syncedContent_, "edit");
    }

    boxes_.endBox();
}

}
