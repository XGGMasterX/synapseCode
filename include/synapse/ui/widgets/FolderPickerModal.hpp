#pragma once

#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"
#include "synapse/ui/theme/ThemeEngine.hpp"
#include "synapse/ui/widgets/BoxWidgets.hpp"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace synapse::ui::widgets {

using FolderPickerRequestFn = std::function<void(
    const std::filesystem::path& startDir,
    const std::string& title,
    std::function<void(const std::filesystem::path&)> onSelected)>;

class FolderPickerModal {
public:
    FolderPickerModal(
        core::i18n::ILocalizationService& i18n,
        const core::filesystem::IFileSystem& fileSystem,
        const BoxWidgets& boxes,
        const theme::ThemeEngine& theme);

    void open(
        const std::filesystem::path& startDir,
        const std::string& title,
        std::function<void(const std::filesystem::path&)> onSelected);

    void render();

private:
    struct DirRow {
        std::filesystem::path path;
        std::string name;
        std::string projectTag;
    };

    void navigateTo(const std::filesystem::path& dir);
    void refreshEntries();
    std::string detectProjectTag(const std::filesystem::path& dir) const;

    core::i18n::ILocalizationService& i18n_;
    const core::filesystem::IFileSystem& fileSystem_;
    const BoxWidgets& boxes_;
    const theme::ThemeEngine& theme_;

    bool openRequested_{false};
    std::string title_;
    std::filesystem::path currentDir_;
    std::filesystem::path selectedDir_;
    std::string pathInput_;
    std::string filterInput_;
    bool showHidden_{false};
    std::vector<DirRow> entries_;
    std::function<void(const std::filesystem::path&)> onSelected_;
};

}
