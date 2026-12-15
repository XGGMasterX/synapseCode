#include "synapse/ui/views/CodeEditorView.hpp"

#include <algorithm>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

namespace {

struct CursorCallbackContext {
    const core::editor::Document* doc{nullptr};
    core::editor::CursorPosition* cursor{nullptr};
};

int editorInputCallback(ImGuiInputTextCallbackData* data) {
    auto* ctx = static_cast<CursorCallbackContext*>(data->UserData);
    if (ctx != nullptr && ctx->doc != nullptr && ctx->cursor != nullptr) {
        const std::size_t offset = data->CursorPos >= 0 ? static_cast<std::size_t>(data->CursorPos) : 0;
        *ctx->cursor = ctx->doc->positionFromOffset(offset);
    }
    return 0;
}

}

CodeEditorView::CodeEditorView(
    core::i18n::ILocalizationService& i18n,
    core::editor::EditorService& editor,
    const core::syntax::SyntaxTokenizerRegistry& tokenizers,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      editor_(editor),
      tokenizers_(tokenizers),
      boxes_(boxes),
      theme_(theme) {}

core::editor::CursorPosition CodeEditorView::cursorPosition() const noexcept {
    return cursor_;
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

void CodeEditorView::render(const ImVec2& size) {
    if (!boxes_.beginPanelBox("##CodeEditorPanel", size, false)) {
        boxes_.endPanelBox();
        return;
    }

    const auto& p = theme_.palette();
    const auto* activeDoc = editor_.activeDocument();

    boxes_.sectionHeader(
        i18n_.translate("editor.title"),
        activeDoc != nullptr ? activeDoc->languageId() : "");

    const auto& tabs = editor_.tabs();
    if (!tabs.empty()) {
        std::optional<std::size_t> tabToClose;
        for (std::size_t i = 0; i < tabs.size(); ++i) {
            const bool isActive = editor_.activeIndex().has_value() && *editor_.activeIndex() == i;
            bool closeRequested = false;
            if (boxes_.boxTab(
                    "##tab_" + std::to_string(i),
                    tabs[i].document->displayName(),
                    isActive,
                    tabs[i].document->isDirty(),
                    &closeRequested)) {
                editor_.setActiveTab(i);
            }
            if (closeRequested) {
                tabToClose = i;
            }
            if (i + 1 < tabs.size()) {
                ImGui::SameLine();
            }
        }
        if (tabToClose.has_value()) {
            editor_.closeTab(*tabToClose);
        }
    }

    activeDoc = editor_.activeDocument();
    if (activeDoc == nullptr) {
        ImGui::Spacing();
        if (boxes_.beginCardBox("##EmptyEditorCard")) {
            ImGui::TextColored(p.textPrimary, "%s", i18n_.translate("editor.empty_title").c_str());
            ImGui::Spacing();
            ImGui::TextWrapped("%s", i18n_.translate("editor.empty_hint").c_str());
        }
        boxes_.endCardBox();
        boxes_.endPanelBox();
        return;
    }

    if (syncedPath_ != activeDoc->path().generic_string() || editBuffer_ != activeDoc->content()) {
        syncedPath_ = activeDoc->path().generic_string();
        editBuffer_ = activeDoc->content();
    }

    if (boxes_.beginCardBox("##EditorToolbarCard")) {
        boxes_.badge(
            activeDoc->isDirty() ? i18n_.translate("editor.dirty_badge") : i18n_.translate("editor.saved_badge"),
            activeDoc->isDirty() ? p.warning : p.success);
        ImGui::SameLine();
        boxes_.badge(
            i18n_.translate("editor.lines_label") + ": " + std::to_string(activeDoc->lineCount()),
            p.borderStrong);
        ImGui::SameLine();
        if (boxes_.boxToggle("Syntax##PreviewToggle", previewMode_, ImVec2(76.0f, 22.0f))) {
            previewMode_ = !previewMode_;
        }
    }
    boxes_.endCardBox();

    const float editorAvailH = std::max(ImGui::GetContentRegionAvail().y, 120.0f);
    if (theme_.codeFont() != nullptr) {
        ImGui::PushFont(theme_.codeFont());
    }

    if (previewMode_) {
        if (boxes_.beginCardBox("##SyntaxPreviewBox", ImVec2(0.0f, editorAvailH))) {
            const auto& tokenizer = tokenizers_.resolve(activeDoc->languageId());
            const auto lines = activeDoc->lines();
            for (std::size_t idx = 0; idx < lines.size(); ++idx) {
                ImGui::TextColored(p.textMuted, "%4zu | ", idx + 1);
                ImGui::SameLine(0.0f, 0.0f);
                const auto tokens = tokenizer.tokenizeLine(lines[idx]);
                if (tokens.empty()) {
                    ImGui::NewLine();
                    continue;
                }
                for (std::size_t t = 0; t < tokens.size(); ++t) {
                    const std::string slice = lines[idx].substr(tokens[t].start, tokens[t].length);
                    ImGui::TextColored(colorForToken(tokens[t].kind), "%s", slice.c_str());
                    if (t + 1 < tokens.size()) {
                        ImGui::SameLine(0.0f, 0.0f);
                    }
                }
            }
        }
        boxes_.endCardBox();
    } else {
        const float gutterWidth = 52.0f;
        const float contentWidth = std::max(ImGui::GetContentRegionAvail().x - gutterWidth - 8.0f, 120.0f);

        if (boxes_.beginCardBox("##LineGutterBox", ImVec2(gutterWidth, editorAvailH))) {
            const std::size_t totalLines = activeDoc->lineCount();
            for (std::size_t lineNo = 1; lineNo <= totalLines; ++lineNo) {
                ImGui::TextColored(
                    lineNo == cursor_.line ? p.accent : p.textMuted,
                    "%4zu",
                    lineNo);
            }
        }
        boxes_.endCardBox();

        ImGui::SameLine();

        CursorCallbackContext cbCtx{activeDoc, &cursor_};
        ImGui::PushStyleColor(ImGuiCol_FrameBg, p.inputBg);
        ImGui::PushStyleColor(ImGuiCol_Border, p.borderStrong);
        const bool edited = ImGui::InputTextMultiline(
            "##CodeTextArea",
            &editBuffer_,
            ImVec2(contentWidth, editorAvailH),
            ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackAlways,
            editorInputCallback,
            &cbCtx);
        ImGui::PopStyleColor(2);

        if (edited) {
            editor_.applyEdit(editBuffer_, "typing");
        }
    }

    if (theme_.codeFont() != nullptr) {
        ImGui::PopFont();
    }

    boxes_.endPanelBox();
}

}
