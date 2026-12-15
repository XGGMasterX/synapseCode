#pragma once

#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/syntax/SyntaxTokenizer.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <string>

namespace synapse::ui::views {

class CodeEditorView final : public IView {
public:
    CodeEditorView(
        core::i18n::ILocalizationService& i18n,
        core::editor::EditorService& editor,
        const core::syntax::SyntaxTokenizerRegistry& tokenizers,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void render(const ImVec2& size) override;

    core::editor::CursorPosition cursorPosition() const noexcept;

private:
    ImVec4 colorForToken(core::syntax::TokenKind kind) const;

    core::i18n::ILocalizationService& i18n_;
    core::editor::EditorService& editor_;
    const core::syntax::SyntaxTokenizerRegistry& tokenizers_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::string editBuffer_;
    std::string syncedPath_;
    bool previewMode_{false};
    core::editor::CursorPosition cursor_{1, 1};
};

}
