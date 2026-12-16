#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace synapse::core::diff {

enum class DiffLineKind {
    Context,
    Removed,
    Added
};

enum class LineChangeKind {
    None,
    Added,
    Modified,
    Deleted
};

struct LineChangeMarker {
    LineChangeKind kind{LineChangeKind::None};
    int hunkIndex{-1};
};

struct DiffLine {
    DiffLineKind kind{DiffLineKind::Context};
    std::string text;
    std::size_t oldLineNumber{0};
    std::size_t newLineNumber{0};
    bool included{true};
    int hunkIndex{-1};
};

struct DiffHunk {
    std::size_t startLineIndex{0};
    std::size_t endLineIndex{0};
    bool resolved{false};
};

struct LineDiffDocument {
    std::vector<DiffLine> lines;
    std::vector<DiffHunk> hunks;
    bool trailingNewline{true};

    std::string buildResultText() const;
    std::size_t pendingHunkCount() const noexcept;
};

class LineDiffEngine {
public:
    static std::vector<std::string> splitLines(const std::string& text, bool& hadTrailingNewline);
    static LineDiffDocument compute(const std::string& originalText, const std::string& proposedText);
    static std::vector<LineChangeMarker> computeGutterMarkers(
        const LineDiffDocument& diff,
        std::size_t newLineCount);
};

}
