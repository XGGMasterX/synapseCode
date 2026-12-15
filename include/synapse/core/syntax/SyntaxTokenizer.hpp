#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace synapse::core::syntax {

enum class TokenKind {
    Plain,
    Keyword,
    Type,
    String,
    Number,
    Comment,
    Preprocessor,
    Function
};

struct SyntaxToken {
    std::size_t start{0};
    std::size_t length{0};
    TokenKind kind{TokenKind::Plain};
};

class ISyntaxTokenizer {
public:
    virtual ~ISyntaxTokenizer() = default;
    virtual std::string languageId() const = 0;
    virtual std::vector<SyntaxToken> tokenizeLine(std::string_view line) const = 0;
};

class SyntaxTokenizerRegistry {
public:
    SyntaxTokenizerRegistry();

    void registerTokenizer(std::unique_ptr<ISyntaxTokenizer> tokenizer);
    const ISyntaxTokenizer& resolve(const std::string& languageId) const;

private:
    std::unordered_map<std::string, std::unique_ptr<ISyntaxTokenizer>> tokenizers_;
    std::unique_ptr<ISyntaxTokenizer> fallback_;
};

}
