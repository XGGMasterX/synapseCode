#pragma once

#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/git/IGitService.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/core/project/WorkspaceService.hpp"
#include "synapse/ui/views/IView.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace synapse::ui::views {

class ExplorerView final : public IView {
public:
    ExplorerView(
        core::i18n::ILocalizationService& i18n,
        const core::filesystem::IFileSystem& fileSystem,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        const core::diff::AgentChangeReviewService& reviewService,
        const core::git::IGitService& gitService,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme,
        std::function<void()> onFileOpened = {},
        std::function<void()> onFilesystemMutated = {});

    void invalidateCache();
    std::vector<std::filesystem::path> watchedDirectories() const;
    bool consumeWatchListDirty() noexcept;

    void render(const ImVec2& size) override;

private:
    enum class ActionKind {
        None,
        NewFile,
        NewFolder,
        Rename,
        Delete,
    };

    const std::vector<core::filesystem::FileEntry>& entriesFor(const std::filesystem::path& dir);
    void renderDirectoryChildren(const std::filesystem::path& dir, int depth);
    void renderFilteredMatches(const std::filesystem::path& dir, int depth, std::size_t& renderedCount);
    void renderEntryContextMenu(const std::string& popupId, const std::filesystem::path& entryPath, bool isDirectory);
    void beginActionModal(ActionKind kind, const std::filesystem::path& targetPath, bool targetIsDirectory);
    void renderActionModal();
    bool executePendingAction();
    void updateExpandedDirsAfterRename(const std::filesystem::path& oldPath, const std::filesystem::path& newPath);
    bool directoryHasPendingAgent(const std::filesystem::path& dirPath) const;
    void syncConfigRootInput();

    core::i18n::ILocalizationService& i18n_;
    const core::filesystem::IFileSystem& fileSystem_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    const core::diff::AgentChangeReviewService& reviewService_;
    const core::git::IGitService& gitService_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::function<void()> onFileOpened_;
    std::function<void()> onFilesystemMutated_;

    std::string filterText_;
    std::string configRootInput_;
    std::string syncedRoot_;
    std::string syncedProjectRoot_;
    std::filesystem::path browseRoot_;
    bool watchListDirty_{true};
    std::unordered_set<std::string> expandedDirs_;
    std::unordered_map<std::string, std::vector<core::filesystem::FileEntry>> dirCache_;

    ActionKind pendingAction_{ActionKind::None};
    std::filesystem::path actionTargetPath_;
    bool actionTargetIsDir_{false};
    std::string actionInput_;
    std::string actionError_;
    bool openActionModalRequested_{false};
    bool focusActionInput_{false};
};

}
