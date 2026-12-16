#include "synapse/core/editor/Document.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace synapse::core::editor {

namespace {

std::string toLowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return text;
}

}

Document::Document(std::filesystem::path path, std::string content)
    : path_(std::move(path)),
      content_(std::move(content)),
      languageId_(detectLanguageId(path_)) {}

const std::filesystem::path& Document::path() const noexcept {
    return path_;
}

void Document::setPath(std::filesystem::path nextPath) {
    path_ = std::move(nextPath);
    languageId_ = detectLanguageId(path_);
}

std::string Document::displayName() const {
    if (path_.empty()) {
        return "untitled";
    }
    return path_.filename().string();
}

const std::string& Document::content() const noexcept {
    return content_;
}

const std::string& Document::languageId() const noexcept {
    return languageId_;
}

bool Document::isDirty() const noexcept {
    return dirty_;
}

void Document::setContent(std::string content, bool markDirty) {
    content_ = std::move(content);
    dirty_ = markDirty;
}

void Document::markSaved() noexcept {
    dirty_ = false;
}

std::size_t Document::lineCount() const noexcept {
    if (content_.empty()) {
        return 1;
    }
    return static_cast<std::size_t>(std::count(content_.begin(), content_.end(), '\n')) + 1;
}

std::size_t Document::characterCount() const noexcept {
    return content_.size();
}

std::vector<std::string> Document::lines() const {
    std::vector<std::string> result;
    std::size_t start = 0;
    while (start <= content_.size()) {
        const std::size_t pos = content_.find('\n', start);
        if (pos == std::string::npos) {
            std::string line = content_.substr(start);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            result.push_back(std::move(line));
            break;
        }
        std::string line = content_.substr(start, pos - start);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        result.push_back(std::move(line));
        start = pos + 1;
    }
    return result;
}

std::string Document::readLineRange(std::size_t startLine, std::size_t endLine) const {
    const auto allLines = lines();
    if (allLines.empty() || startLine == 0 || startLine > allLines.size()) {
        return {};
    }
    const std::size_t clampedEnd = std::min(endLine, allLines.size());
    if (clampedEnd < startLine) {
        return {};
    }
    std::ostringstream out;
    for (std::size_t i = startLine; i <= clampedEnd; ++i) {
        out << allLines[i - 1];
        if (i < clampedEnd) {
            out << '\n';
        }
    }
    return out.str();
}

CursorPosition Document::positionFromOffset(std::size_t offset) const {
    const std::size_t clamped = std::min(offset, content_.size());
    CursorPosition pos{1, 1};
    for (std::size_t i = 0; i < clamped; ++i) {
        if (content_[i] == '\n') {
            ++pos.line;
            pos.column = 1;
        } else {
            ++pos.column;
        }
    }
    return pos;
}

std::string Document::detectLanguageId(const std::filesystem::path& path) {
    const std::string filename = toLowerAscii(path.filename().string());
    const std::string ext = toLowerAscii(path.extension().string());

    if (filename == "cmakelists.txt" || ext == ".cmake") {
        return "cmake";
    }
    if (filename.find("gradle") != std::string::npos || ext == ".gradle") {
        return "gradle";
    }
    if (ext == ".cpp" || ext == ".cc" || ext == ".cxx" || ext == ".c" ||
        ext == ".hpp" || ext == ".hh" || ext == ".hxx" || ext == ".h") {
        return "cpp";
    }
    if (ext == ".java") {
        return "java";
    }
    if (ext == ".kt" || ext == ".kts") {
        return "kotlin";
    }
    if (ext == ".json") {
        return "json";
    }
    if (ext == ".py" || ext == ".pyw") {
        return "python";
    }
    if (ext == ".js" || ext == ".mjs" || ext == ".cjs" || ext == ".jsx") {
        return "javascript";
    }
    if (ext == ".ts" || ext == ".mts" || ext == ".cts" || ext == ".tsx") {
        return "typescript";
    }
    if (ext == ".rs") {
        return "rust";
    }
    if (ext == ".go") {
        return "go";
    }
    if (ext == ".cs") {
        return "csharp";
    }
    if (ext == ".sh" || ext == ".bash" || ext == ".zsh" || filename == ".bashrc" || filename == ".zshrc") {
        return "shell";
    }
    if (ext == ".yml" || ext == ".yaml") {
        return "yaml";
    }
    if (ext == ".toml") {
        return "toml";
    }
    if (ext == ".xml" || ext == ".svg" || ext == ".csproj" || ext == ".plist") {
        return "xml";
    }
    if (ext == ".html" || ext == ".htm") {
        return "html";
    }
    if (ext == ".css" || ext == ".scss") {
        return "css";
    }
    if (ext == ".sql") {
        return "sql";
    }
    if (ext == ".md" || ext == ".markdown") {
        return "markdown";
    }
    if (ext == ".glsl" || ext == ".vert" || ext == ".frag" || ext == ".comp" ||
        ext == ".geom" || ext == ".tesc" || ext == ".tese") {
        return "glsl";
    }
    return "plaintext";
}

}
