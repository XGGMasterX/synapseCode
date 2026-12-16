#pragma once

#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/diff/LineDiffEngine.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/git/IGitService.hpp"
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
        std::function<void()> onFileModified = {},
        const core::filesystem::IFileSystem* fileSystem = nullptr,
        const core::git::IGitService* gitService = nullptr);

    void render(const ImVec2& size) override;
    void setShowMinimap(bool show) noexcept;
    void jumpToLine(std::size_t oneBasedLine);
    void openGitDiff(
        const std::string& relativePath,
        const std::filesystem::path& absolutePath,
        core::git::GitFileState state,
        std::size_t focusOneBasedLine = 0);
    void closeGitDiff();
    void invalidateGitDiff();

    core::editor::CursorPosition cursorPosition() const noexcept;

private:
    void renderInlineAgentReview(
        const core::editor::Document& doc,
        const core::diff::PendingFileReview& review);
    void recomputeGitDiff();
    void syncEditorGitBase(const core::editor::Document& doc);
    void renderGitDiffViewer();

    ImVec4 colorForToken(core::syntax::TokenKind kind) const;

    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    core::diff::AgentChangeReviewService& reviewService_;
    const core::syntax::SyntaxTokenizerRegistry& tokenizers_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::function<void()> onFileModified_;
    const core::filesystem::IFileSystem* fileSystem_{nullptr};
    const core::git::IGitService* gitService_{nullptr};
    widgets::CodeEditorWidget codeWidget_;

    std::string syncedPath_;
    std::string syncedContent_;
    std::string syncedGitBasePath_;
    bool gitBaseDirty_{true};

    bool gitDiffOpen_{false};
    bool gitDiffDirty_{false};
    std::string gitDiffRelPath_;
    std::filesystem::path gitDiffAbsPath_;
    core::git::GitFileState gitDiffState_{core::git::GitFileState::Unmodified};
    core::diff::LineDiffDocument gitDiffDoc_;
    std::size_t gitDiffAdded_{0};
    std::size_t gitDiffRemoved_{0};
    std::size_t gitDiffPendingScrollLine_{0};
    std::size_t gitDiffLastTopNewLine_{0};
};

}
