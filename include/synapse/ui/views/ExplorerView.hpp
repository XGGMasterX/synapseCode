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
#include <unordered_set>

namespace synapse::ui::views {

class ExplorerView final : public IView {
public:
    ExplorerView(
        core::i18n::ILocalizationService& i18n,
        core::project::WorkspaceService& workspace,
        core::editor::EditorService& editor,
        const core::diff::AgentChangeReviewService& reviewService,
        const core::git::IGitService& gitService,
        const widgets::BoxWidgets& boxes,
        const theme::ThemeEngine& theme,
        std::function<void()> onFileOpened = {});

    void render(const ImVec2& size) override;

private:
    void renderEntry(const core::filesystem::FileEntry& entry, int depth);
    bool matchesFilter(const core::filesystem::FileEntry& entry) const;
    bool directoryHasPendingAgent(const std::filesystem::path& dirPath) const;

    core::i18n::ILocalizationService& i18n_;
    core::project::WorkspaceService& workspace_;
    core::editor::EditorService& editor_;
    const core::diff::AgentChangeReviewService& reviewService_;
    const core::git::IGitService& gitService_;
    const widgets::BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;
    std::function<void()> onFileOpened_;
    std::string filterText_;
    std::string syncedRoot_;
    std::unordered_set<std::string> expandedDirs_;
};

}
