#pragma once

#include "synapse/core/editor/CommandHistory.hpp"
#include "synapse/core/editor/Document.hpp"
#include "synapse/core/events/IEventBus.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace synapse::core::editor {

struct OpenTab {
    std::unique_ptr<Document> document;
    CommandHistory history;
};

class EditorService {
public:
    EditorService(
        const filesystem::IFileSystem& fileSystem,
        events::IEventBus* eventBus = nullptr);

    bool openFile(const std::filesystem::path& path);
    bool reloadFile(const std::filesystem::path& path);
    bool reloadUnmodifiedOpenFiles();
    bool saveActive();
    bool saveFile(const std::filesystem::path& path);
    void closeTab(std::size_t index);
    void setActiveTab(std::size_t index);
    void handlePathRenamed(
        const std::filesystem::path& oldPath,
        const std::filesystem::path& newPath);
    void handlePathDeleted(const std::filesystem::path& deletedPath);

    bool applyEdit(const std::string& nextContent, const std::string& label = "edit");
    bool patchFile(
        const std::filesystem::path& path,
        const std::string& oldText,
        const std::string& newText);
    bool undo();
    bool redo();

    bool canUndo() const noexcept;
    bool canRedo() const noexcept;

    Document* activeDocument() noexcept;
    const Document* activeDocument() const noexcept;
    std::optional<std::size_t> activeIndex() const noexcept;
    const std::vector<OpenTab>& tabs() const noexcept;

private:
    std::optional<std::size_t> findTabByPath(const std::filesystem::path& path) const;

    const filesystem::IFileSystem& fileSystem_;
    events::IEventBus* eventBus_{nullptr};
    std::vector<OpenTab> tabs_;
    std::optional<std::size_t> activeIndex_;
};

}
