#include "synapse/core/diff/LineDiffEngine.hpp"

#include <algorithm>
#include <cstdint>
#include <sstream>

namespace synapse::core::diff {

std::vector<std::string> LineDiffEngine::splitLines(const std::string& text, bool& hadTrailingNewline) {
    std::vector<std::string> out;
    hadTrailingNewline = !text.empty() && text.back() == '\n';
    if (text.empty()) {
        return out;
    }

    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t nl = text.find('\n', start);
        if (nl == std::string::npos) {
            std::string line = text.substr(start);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            out.push_back(std::move(line));
            break;
        }
        std::string line = text.substr(start, nl - start);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        out.push_back(std::move(line));
        start = nl + 1;
    }
    return out;
}

LineDiffDocument LineDiffEngine::compute(const std::string& originalText, const std::string& proposedText) {
    LineDiffDocument doc;
    bool oldTrailing = false;
    bool newTrailing = false;
    const auto oldLines = splitLines(originalText, oldTrailing);
    const auto newLines = splitLines(proposedText, newTrailing);
    doc.trailingNewline = newTrailing || (newLines.empty() && oldTrailing);

    std::size_t prefix = 0;
    const std::size_t minLen = std::min(oldLines.size(), newLines.size());
    while (prefix < minLen && oldLines[prefix] == newLines[prefix]) {
        ++prefix;
    }

    std::size_t suffix = 0;
    while (suffix < (oldLines.size() - prefix) &&
           suffix < (newLines.size() - prefix) &&
           oldLines[oldLines.size() - 1 - suffix] == newLines[newLines.size() - 1 - suffix]) {
        ++suffix;
    }

    std::size_t oldLineNo = 1;
    std::size_t newLineNo = 1;

    for (std::size_t i = 0; i < prefix; ++i) {
        doc.lines.push_back(DiffLine{
            DiffLineKind::Context, oldLines[i], oldLineNo++, newLineNo++, true, -1});
    }

    const std::size_t oldMidCount = oldLines.size() - prefix - suffix;
    const std::size_t newMidCount = newLines.size() - prefix - suffix;

    constexpr std::size_t kMaxLcsCells = 4000000;
    if (oldMidCount > 0 && newMidCount > 0 && (oldMidCount * newMidCount) <= kMaxLcsCells) {
        const std::size_t cols = newMidCount + 1;
        std::vector<std::uint32_t> dp((oldMidCount + 1) * cols, 0);

        for (std::size_t i = oldMidCount; i-- > 0;) {
            for (std::size_t j = newMidCount; j-- > 0;) {
                if (oldLines[prefix + i] == newLines[prefix + j]) {
                    dp[i * cols + j] = dp[(i + 1) * cols + (j + 1)] + 1;
                } else {
                    dp[i * cols + j] = std::max(dp[(i + 1) * cols + j], dp[i * cols + (j + 1)]);
                }
            }
        }

        std::size_t i = 0;
        std::size_t j = 0;
        while (i < oldMidCount && j < newMidCount) {
            if (oldLines[prefix + i] == newLines[prefix + j]) {
                doc.lines.push_back(DiffLine{
                    DiffLineKind::Context, oldLines[prefix + i], oldLineNo++, newLineNo++, true, -1});
                ++i;
                ++j;
            } else if (dp[(i + 1) * cols + j] >= dp[i * cols + (j + 1)]) {
                doc.lines.push_back(DiffLine{
                    DiffLineKind::Removed, oldLines[prefix + i], oldLineNo++, 0, false, -1});
                ++i;
            } else {
                doc.lines.push_back(DiffLine{
                    DiffLineKind::Added, newLines[prefix + j], 0, newLineNo++, true, -1});
                ++j;
            }
        }
        while (i < oldMidCount) {
            doc.lines.push_back(DiffLine{
                DiffLineKind::Removed, oldLines[prefix + i], oldLineNo++, 0, false, -1});
            ++i;
        }
        while (j < newMidCount) {
            doc.lines.push_back(DiffLine{
                DiffLineKind::Added, newLines[prefix + j], 0, newLineNo++, true, -1});
            ++j;
        }
    } else {
        for (std::size_t i = 0; i < oldMidCount; ++i) {
            doc.lines.push_back(DiffLine{
                DiffLineKind::Removed, oldLines[prefix + i], oldLineNo++, 0, false, -1});
        }
        for (std::size_t j = 0; j < newMidCount; ++j) {
            doc.lines.push_back(DiffLine{
                DiffLineKind::Added, newLines[prefix + j], 0, newLineNo++, true, -1});
        }
    }

    for (std::size_t i = 0; i < suffix; ++i) {
        const std::size_t idx = oldLines.size() - suffix + i;
        doc.lines.push_back(DiffLine{
            DiffLineKind::Context, oldLines[idx], oldLineNo++, newLineNo++, true, -1});
    }

    std::size_t idx = 0;
    while (idx < doc.lines.size()) {
        if (doc.lines[idx].kind == DiffLineKind::Context) {
            ++idx;
            continue;
        }
        const std::size_t hunkStart = idx;
        const int hunkId = static_cast<int>(doc.hunks.size());
        while (idx < doc.lines.size() && doc.lines[idx].kind != DiffLineKind::Context) {
            doc.lines[idx].hunkIndex = hunkId;
            ++idx;
        }
        doc.hunks.push_back(DiffHunk{hunkStart, idx, false});
    }

    return doc;
}

std::vector<LineChangeMarker> LineDiffEngine::computeGutterMarkers(
    const LineDiffDocument& diff,
    std::size_t newLineCount) {
    std::vector<LineChangeMarker> markers(newLineCount);
    if (newLineCount == 0) {
        return markers;
    }

    for (std::size_t hIdx = 0; hIdx < diff.hunks.size(); ++hIdx) {
        const auto& hunk = diff.hunks[hIdx];
        bool hasRemoved = false;
        bool hasAdded = false;
        for (std::size_t i = hunk.startLineIndex; i < hunk.endLineIndex && i < diff.lines.size(); ++i) {
            if (diff.lines[i].kind == DiffLineKind::Removed) {
                hasRemoved = true;
            } else if (diff.lines[i].kind == DiffLineKind::Added) {
                hasAdded = true;
            }
        }

        if (hasAdded) {
            const LineChangeKind kind = hasRemoved ? LineChangeKind::Modified : LineChangeKind::Added;
            for (std::size_t i = hunk.startLineIndex; i < hunk.endLineIndex && i < diff.lines.size(); ++i) {
                const auto& line = diff.lines[i];
                if (line.kind == DiffLineKind::Added && line.newLineNumber > 0) {
                    const std::size_t zeroIdx = line.newLineNumber - 1;
                    if (zeroIdx < markers.size()) {
                        markers[zeroIdx] = LineChangeMarker{kind, static_cast<int>(hIdx)};
                    }
                }
            }
        } else if (hasRemoved) {
            std::size_t anchorLine = 0;
            bool foundAnchor = false;
            for (std::size_t i = hunk.endLineIndex; i < diff.lines.size(); ++i) {
                if (diff.lines[i].newLineNumber > 0) {
                    anchorLine = diff.lines[i].newLineNumber - 1;
                    foundAnchor = true;
                    break;
                }
            }
            if (!foundAnchor) {
                anchorLine = newLineCount - 1;
            }
            if (anchorLine < markers.size() && markers[anchorLine].kind == LineChangeKind::None) {
                markers[anchorLine] = LineChangeMarker{LineChangeKind::Deleted, static_cast<int>(hIdx)};
            }
        }
    }

    return markers;
}

std::string LineDiffDocument::buildResultText() const {
    std::ostringstream out;
    bool first = true;
    for (const auto& line : lines) {
        if (!line.included) {
            continue;
        }
        if (!first) {
            out << '\n';
        }
        out << line.text;
        first = false;
    }
    if (!first && trailingNewline) {
        out << '\n';
    }
    return out.str();
}

std::size_t LineDiffDocument::pendingHunkCount() const noexcept {
    std::size_t count = 0;
    for (const auto& hunk : hunks) {
        if (!hunk.resolved) {
            ++count;
        }
    }
    return count;
}

}
