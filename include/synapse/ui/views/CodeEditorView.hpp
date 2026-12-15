#pragma once

#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/syntax/SyntaxTokenizer.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"
#include "synapse/ui/widgets/CodeEditorWidget.hpp"

#include <cstddef>
#include <functional>
#include <string>

namespace synapse::ui::views {

class CodeEditorView final : public IView {
public:
    CodeEditorView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        core::diff::AgentChangeReviewService& reviewService,
        const core::syntax::SyntaxTokenizerRegistry& tokenizers,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme,
        std::function<void()> onFileModified = {});

    void render(const ImVec2& size) override;
    void jumpToLine(std::size_t oneBasedLine);

    core::editor::CursorPosition cursorPosition() const noexcept;

private:
    void renderInlineAgentReview(
        const core::editor::Document& doc,
        const core::diff::PendingFileReview& review);

    ImVec4 colorForToken(core::syntax::TokenKind kind) const;

    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    core::diff::AgentChangeReviewService& reviewService_;
    const core::syntax::SyntaxTokenizerRegistry& tokenizers_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::function<void()> onFileModified_;
    widgets::CodeEditorWidget codeWidget_;

    std::string syncedPath_;
    std::string syncedContent_;
};

}
