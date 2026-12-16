#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace synapse::core::editor {

struct CursorPosition {
    std::size_t line{1};
    std::size_t column{1};
};

class Document {
public:
    Document() = default;
    Document(std::filesystem::path path, std::string content);

    const std::filesystem::path& path() const noexcept;
    std::string displayName() const;
    const std::string& content() const noexcept;
    const std::string& languageId() const noexcept;
    bool isDirty() const noexcept;

    void setPath(std::filesystem::path nextPath);
    void setContent(std::string content, bool markDirty = true);
    void markSaved() noexcept;

    std::size_t lineCount() const noexcept;
    std::size_t characterCount() const noexcept;
    std::vector<std::string> lines() const;
    std::string readLineRange(std::size_t startLine, std::size_t endLine) const;
    CursorPosition positionFromOffset(std::size_t offset) const;

    static std::string detectLanguageId(const std::filesystem::path& path);

private:
    std::filesystem::path path_;
    std::string content_;
    std::string languageId_{"plaintext"};
    bool dirty_{false};
};

}
