#pragma once

#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/core/syntax/SyntaxTokenizer.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"
#include "synapse/ui/widgets/CodeEditorWidget.hpp"

#include <cstddef>
#include <string>

namespace synapse::ui::views {

class CodeEditorView final : public IView {
public:
    CodeEditorView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        const core::syntax::SyntaxTokenizerRegistry& tokenizers,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void render(const ImVec2& size) override;
    void jumpToLine(std::size_t oneBasedLine);

    core::editor::CursorPosition cursorPosition() const noexcept;

private:
    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    widgets::CodeEditorWidget codeWidget_;

    std::string syncedPath_;
    std::string syncedContent_;
};

}
