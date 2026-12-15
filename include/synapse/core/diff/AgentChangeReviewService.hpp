#pragma once

#include "synapse/core/diff/LineDiffEngine.hpp"
#include "synapse/core/editor/EditorService.hpp"
#include "synapse/core/events/IEventBus.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace synapse::core::diff {

struct PendingFileReview {
    std::filesystem::path path;
    std::string baseContent;
    std::string proposedContent;
    std::string sourceTool;
    LineDiffDocument diff;
};

class AgentChangeReviewService {
public:
    AgentChangeReviewService(
        const filesystem::IFileSystem& fileSystem,
        editor::EditorService* editorService = nullptr,
        events::IEventBus* eventBus = nullptr);

    void stageAgentChange(
        const std::filesystem::path& path,
        const std::string& baseContent,
        const std::string& proposedContent,
        const std::string& sourceTool = "agent");

    bool hasPendingReview(const std::filesystem::path& path) const;
    bool hasAnyPendingReviews() const noexcept;
    const PendingFileReview* getReview(const std::filesystem::path& path) const;
    std::vector<std::filesystem::path> pendingFiles() const;

    bool toggleLine(const std::filesystem::path& path, std::size_t lineIndex);
    bool acceptHunk(const std::filesystem::path& path, std::size_t hunkIndex);
    bool rejectHunk(const std::filesystem::path& path, std::size_t hunkIndex);
    bool applyReview(const std::filesystem::path& path);
    bool acceptAll(const std::filesystem::path& path);
    bool rejectAll(const std::filesystem::path& path);

private:
    static std::string normalizeKey(const std::filesystem::path& path);
    bool commitToDiskAndClear(const std::string& key, const std::filesystem::path& path, const std::string& finalText);

    const filesystem::IFileSystem& fileSystem_;
    editor::EditorService* editorService_{nullptr};
    events::IEventBus* eventBus_{nullptr};
    std::unordered_map<std::string, PendingFileReview> reviews_;
};

}
