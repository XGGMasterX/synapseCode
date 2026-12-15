#include "synapse/core/diff/AgentChangeReviewService.hpp"
#include "synapse/core/events/Events.hpp"

#include <algorithm>

namespace synapse::core::diff {

AgentChangeReviewService::AgentChangeReviewService(
    const filesystem::IFileSystem& fileSystem,
    editor::EditorService* editorService,
    events::IEventBus* eventBus)
    : fileSystem_(fileSystem),
      editorService_(editorService),
      eventBus_(eventBus) {}

std::string AgentChangeReviewService::normalizeKey(const std::filesystem::path& path) {
    std::error_code ec;
    const auto canonical = std::filesystem::weakly_canonical(path, ec);
    return (ec ? path : canonical).generic_string();
}

void AgentChangeReviewService::stageAgentChange(
    const std::filesystem::path& path,
    const std::string& baseContent,
    const std::string& proposedContent,
    const std::string& sourceTool) {
    const std::string key = normalizeKey(path);
    std::string effectiveBase = baseContent;
    if (const auto existing = reviews_.find(key); existing != reviews_.end()) {
        effectiveBase = existing->second.baseContent;
    }

    if (effectiveBase == proposedContent) {
        reviews_.erase(key);
        if (eventBus_ != nullptr) {
            eventBus_->publish(events::AgentReviewChangedEvent{path, false});
        }
        return;
    }

    PendingFileReview review;
    review.path = path;
    review.baseContent = effectiveBase;
    review.proposedContent = proposedContent;
    review.sourceTool = sourceTool;
    review.diff = LineDiffEngine::compute(effectiveBase, proposedContent);

    reviews_[key] = std::move(review);
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::AgentReviewChangedEvent{path, true});
    }
}

bool AgentChangeReviewService::hasPendingReview(const std::filesystem::path& path) const {
    return reviews_.contains(normalizeKey(path));
}

bool AgentChangeReviewService::hasAnyPendingReviews() const noexcept {
    return !reviews_.empty();
}

const PendingFileReview* AgentChangeReviewService::getReview(const std::filesystem::path& path) const {
    const auto it = reviews_.find(normalizeKey(path));
    if (it == reviews_.end()) {
        return nullptr;
    }
    return &it->second;
}

std::vector<std::filesystem::path> AgentChangeReviewService::pendingFiles() const {
    std::vector<std::filesystem::path> result;
    result.reserve(reviews_.size());
    for (const auto& [key, review] : reviews_) {
        result.push_back(review.path);
    }
    std::sort(result.begin(), result.end());
    return result;
}

bool AgentChangeReviewService::toggleLine(const std::filesystem::path& path, std::size_t lineIndex) {
    const auto it = reviews_.find(normalizeKey(path));
    if (it == reviews_.end() || lineIndex >= it->second.diff.lines.size()) {
        return false;
    }
    auto& line = it->second.diff.lines[lineIndex];
    if (line.kind == DiffLineKind::Context) {
        return false;
    }
    line.included = !line.included;
    if (line.hunkIndex >= 0 && static_cast<std::size_t>(line.hunkIndex) < it->second.diff.hunks.size()) {
        it->second.diff.hunks[static_cast<std::size_t>(line.hunkIndex)].resolved = false;
    }
    return true;
}

bool AgentChangeReviewService::acceptHunk(const std::filesystem::path& path, std::size_t hunkIndex) {
    const std::string key = normalizeKey(path);
    const auto it = reviews_.find(key);
    if (it == reviews_.end() || hunkIndex >= it->second.diff.hunks.size()) {
        return false;
    }
    auto& hunk = it->second.diff.hunks[hunkIndex];
    for (std::size_t i = hunk.startLineIndex; i < hunk.endLineIndex; ++i) {
        auto& line = it->second.diff.lines[i];
        line.included = (line.kind == DiffLineKind::Added);
    }
    hunk.resolved = true;
    if (it->second.diff.pendingHunkCount() == 0) {
        return applyReview(path);
    }
    return true;
}

bool AgentChangeReviewService::rejectHunk(const std::filesystem::path& path, std::size_t hunkIndex) {
    const std::string key = normalizeKey(path);
    const auto it = reviews_.find(key);
    if (it == reviews_.end() || hunkIndex >= it->second.diff.hunks.size()) {
        return false;
    }
    auto& hunk = it->second.diff.hunks[hunkIndex];
    for (std::size_t i = hunk.startLineIndex; i < hunk.endLineIndex; ++i) {
        auto& line = it->second.diff.lines[i];
        line.included = (line.kind == DiffLineKind::Removed);
    }
    hunk.resolved = true;
    if (it->second.diff.pendingHunkCount() == 0) {
        return applyReview(path);
    }
    return true;
}

bool AgentChangeReviewService::commitToDiskAndClear(
    const std::string& key,
    const std::filesystem::path& path,
    const std::string& finalText) {
    if (!fileSystem_.writeText(path, finalText)) {
        return false;
    }
    reviews_.erase(key);
    if (editorService_ != nullptr) {
        editorService_->reloadFile(path);
    }
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::AgentReviewChangedEvent{path, false});
    }
    return true;
}

bool AgentChangeReviewService::applyReview(const std::filesystem::path& path) {
    const std::string key = normalizeKey(path);
    const auto it = reviews_.find(key);
    if (it == reviews_.end()) {
        return false;
    }
    const std::string finalText = it->second.diff.buildResultText();
    const auto targetPath = it->second.path;
    return commitToDiskAndClear(key, targetPath, finalText);
}

bool AgentChangeReviewService::acceptAll(const std::filesystem::path& path) {
    const std::string key = normalizeKey(path);
    const auto it = reviews_.find(key);
    if (it == reviews_.end()) {
        return false;
    }
    const std::string finalText = it->second.proposedContent;
    const auto targetPath = it->second.path;
    return commitToDiskAndClear(key, targetPath, finalText);
}

bool AgentChangeReviewService::rejectAll(const std::filesystem::path& path) {
    const std::string key = normalizeKey(path);
    const auto it = reviews_.find(key);
    if (it == reviews_.end()) {
        return false;
    }
    const std::string originalText = it->second.baseContent;
    const auto targetPath = it->second.path;
    return commitToDiskAndClear(key, targetPath, originalText);
}

}
