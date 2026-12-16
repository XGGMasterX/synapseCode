#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/Events.hpp"

namespace synapse::core::editor {

EditorService::EditorService(
    const filesystem::IFileSystem& fileSystem,
    events::IEventBus* eventBus)
    : fileSystem_(fileSystem), eventBus_(eventBus) {}

std::optional<std::size_t> EditorService::findTabByPath(const std::filesystem::path& path) const {
    std::error_code ec;
    const auto normalized = std::filesystem::weakly_canonical(path, ec);
    for (std::size_t i = 0; i < tabs_.size(); ++i) {
        std::error_code tabEc;
        const auto tabNorm = std::filesystem::weakly_canonical(tabs_[i].document->path(), tabEc);
        if ((!ec && !tabEc && tabNorm == normalized) || tabs_[i].document->path() == path) {
            return i;
        }
    }
    return std::nullopt;
}

bool EditorService::openFile(const std::filesystem::path& path) {
    if (const auto existing = findTabByPath(path); existing.has_value()) {
        activeIndex_ = *existing;
        return true;
    }

    const auto content = fileSystem_.readText(path);
    if (!content.has_value()) {
        return false;
    }

    OpenTab tab;
    tab.document = std::make_unique<Document>(path, *content);
    tabs_.push_back(std::move(tab));
    activeIndex_ = tabs_.size() - 1;

    if (eventBus_ != nullptr) {
        eventBus_->publish(events::DocumentOpenedEvent{path});
    }
    return true;
}

bool EditorService::reloadFile(const std::filesystem::path& path) {
    const auto existing = findTabByPath(path);
    if (!existing.has_value()) {
        return openFile(path);
    }
    const auto content = fileSystem_.readText(path);
    if (!content.has_value()) {
        return false;
    }
    tabs_[*existing].document->setContent(*content, false);
    tabs_[*existing].history.clear();
    return true;
}

bool EditorService::reloadUnmodifiedOpenFiles() {
    bool anyReloaded = false;
    for (auto& tab : tabs_) {
        if (tab.document->isDirty()) {
            continue;
        }
        const auto diskContent = fileSystem_.readText(tab.document->path());
        if (diskContent.has_value() && *diskContent != tab.document->content()) {
            tab.document->setContent(*diskContent, false);
            tab.history.clear();
            anyReloaded = true;
        }
    }
    return anyReloaded;
}

bool EditorService::saveActive() {
    if (!activeIndex_.has_value() || *activeIndex_ >= tabs_.size()) {
        return false;
    }
    auto& doc = *tabs_[*activeIndex_].document;
    if (!fileSystem_.writeText(doc.path(), doc.content())) {
        return false;
    }
    doc.markSaved();
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::DocumentSavedEvent{doc.path()});
    }
    return true;
}

bool EditorService::saveFile(const std::filesystem::path& path) {
    const auto index = findTabByPath(path);
    if (!index.has_value()) {
        return false;
    }
    auto& doc = *tabs_[*index].document;
    if (!fileSystem_.writeText(doc.path(), doc.content())) {
        return false;
    }
    doc.markSaved();
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::DocumentSavedEvent{doc.path()});
    }
    return true;
}

void EditorService::closeTab(std::size_t index) {
    if (index >= tabs_.size()) {
        return;
    }
    tabs_.erase(tabs_.begin() + static_cast<std::ptrdiff_t>(index));
    if (tabs_.empty()) {
        activeIndex_.reset();
        return;
    }
    if (activeIndex_.has_value()) {
        if (*activeIndex_ >= tabs_.size()) {
            activeIndex_ = tabs_.size() - 1;
        } else if (*activeIndex_ > index) {
            *activeIndex_ -= 1;
        }
    }
}

void EditorService::setActiveTab(std::size_t index) {
    if (index < tabs_.size()) {
        activeIndex_ = index;
    }
}

void EditorService::handlePathRenamed(
    const std::filesystem::path& oldPath,
    const std::filesystem::path& newPath) {
    std::error_code ec;
    const auto normOld = std::filesystem::weakly_canonical(oldPath, ec);
    const std::string oldStr = (ec ? oldPath : normOld).generic_string();
    const std::string oldPrefix = oldStr + "/";

    for (auto& tab : tabs_) {
        std::error_code tabEc;
        const auto normTab = std::filesystem::weakly_canonical(tab.document->path(), tabEc);
        const std::string tabStr = (tabEc ? tab.document->path() : normTab).generic_string();
        if (tabStr == oldStr || tab.document->path() == oldPath) {
            tab.document->setPath(newPath);
        } else if (tabStr.rfind(oldPrefix, 0) == 0) {
            const std::string rel = tabStr.substr(oldPrefix.size());
            tab.document->setPath(newPath / std::filesystem::path(rel));
        }
    }
}

void EditorService::handlePathDeleted(const std::filesystem::path& deletedPath) {
    std::error_code ec;
    const auto normDel = std::filesystem::weakly_canonical(deletedPath, ec);
    const std::string delStr = (ec ? deletedPath : normDel).generic_string();
    const std::string delPrefix = delStr + "/";

    for (std::size_t i = tabs_.size(); i > 0; --i) {
        const std::size_t idx = i - 1;
        std::error_code tabEc;
        const auto normTab = std::filesystem::weakly_canonical(tabs_[idx].document->path(), tabEc);
        const std::string tabStr = (tabEc ? tabs_[idx].document->path() : normTab).generic_string();
        if (tabStr == delStr || tabs_[idx].document->path() == deletedPath || tabStr.rfind(delPrefix, 0) == 0) {
            closeTab(idx);
        }
    }
}

bool EditorService::applyEdit(const std::string& nextContent, const std::string& label) {
    if (!activeIndex_.has_value() || *activeIndex_ >= tabs_.size()) {
        return false;
    }
    auto& tab = tabs_[*activeIndex_];
    if (tab.document->content() == nextContent) {
        return false;
    }
    auto cmd = std::make_unique<ReplaceContentCommand>(
        *tab.document,
        tab.document->content(),
        nextContent,
        label);
    tab.history.execute(std::move(cmd));

    if (eventBus_ != nullptr) {
        eventBus_->publish(events::DocumentModifiedEvent{tab.document->path(), true});
    }
    return true;
}

bool EditorService::patchFile(
    const std::filesystem::path& path,
    const std::string& oldText,
    const std::string& newText) {
    if (oldText.empty()) {
        return false;
    }
    if (!openFile(path)) {
        return false;
    }
    auto* doc = activeDocument();
    if (doc == nullptr) {
        return false;
    }
    const std::size_t pos = doc->content().find(oldText);
    if (pos == std::string::npos) {
        return false;
    }
    std::string updated = doc->content();
    updated.replace(pos, oldText.size(), newText);
    if (!applyEdit(updated, "patch")) {
        return false;
    }
    return saveActive();
}

bool EditorService::undo() {
    if (!activeIndex_.has_value() || *activeIndex_ >= tabs_.size()) {
        return false;
    }
    auto& tab = tabs_[*activeIndex_];
    if (!tab.history.undo()) {
        return false;
    }
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::DocumentModifiedEvent{tab.document->path(), tab.document->isDirty()});
    }
    return true;
}

bool EditorService::redo() {
    if (!activeIndex_.has_value() || *activeIndex_ >= tabs_.size()) {
        return false;
    }
    auto& tab = tabs_[*activeIndex_];
    if (!tab.history.redo()) {
        return false;
    }
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::DocumentModifiedEvent{tab.document->path(), tab.document->isDirty()});
    }
    return true;
}

bool EditorService::canUndo() const noexcept {
    if (!activeIndex_.has_value() || *activeIndex_ >= tabs_.size()) {
        return false;
    }
    return tabs_[*activeIndex_].history.canUndo();
}

bool EditorService::canRedo() const noexcept {
    if (!activeIndex_.has_value() || *activeIndex_ >= tabs_.size()) {
        return false;
    }
    return tabs_[*activeIndex_].history.canRedo();
}

Document* EditorService::activeDocument() noexcept {
    if (!activeIndex_.has_value() || *activeIndex_ >= tabs_.size()) {
        return nullptr;
    }
    return tabs_[*activeIndex_].document.get();
}

const Document* EditorService::activeDocument() const noexcept {
    if (!activeIndex_.has_value() || *activeIndex_ >= tabs_.size()) {
        return nullptr;
    }
    return tabs_[*activeIndex_].document.get();
}

std::optional<std::size_t> EditorService::activeIndex() const noexcept {
    return activeIndex_;
}

const std::vector<OpenTab>& EditorService::tabs() const noexcept {
    return tabs_;
}

}
