#include "synapse/core/syntax/SyntaxTokenizer.hpp"

#include <cctype>
#include <unordered_set>

namespace synapse::core::syntax {

namespace {

bool isIdentStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool isIdentChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

class PlainTextTokenizer final : public ISyntaxTokenizer {
public:
    std::string languageId() const override { return "plaintext"; }

    std::vector<SyntaxToken> tokenizeLine(std::string_view line) const override {
        if (line.empty()) {
            return {};
        }
        return {SyntaxToken{0, line.size(), TokenKind::Plain}};
    }
};

class RuleBasedTokenizer final : public ISyntaxTokenizer {
public:
    RuleBasedTokenizer(
        std::string langId,
        std::unordered_set<std::string> keywords,
        std::unordered_set<std::string> types,
        std::string lineCommentPrefix,
        bool supportPreprocessor)
        : languageId_(std::move(langId)),
          keywords_(std::move(keywords)),
          types_(std::move(types)),
          lineCommentPrefix_(std::move(lineCommentPrefix)),
          supportPreprocessor_(supportPreprocessor) {}

    std::string languageId() const override { return languageId_; }

    std::vector<SyntaxToken> tokenizeLine(std::string_view line) const override {
        std::vector<SyntaxToken> tokens;
        std::size_t i = 0;
        const std::size_t n = line.size();

        if (supportPreprocessor_) {
            std::size_t firstNonSpace = 0;
            while (firstNonSpace < n && std::isspace(static_cast<unsigned char>(line[firstNonSpace])) != 0) {
                ++firstNonSpace;
            }
            if (firstNonSpace < n && line[firstNonSpace] == '#') {
                tokens.push_back(SyntaxToken{0, n, TokenKind::Preprocessor});
                return tokens;
            }
        }

        while (i < n) {
            if (!lineCommentPrefix_.empty() &&
                i + lineCommentPrefix_.size() <= n &&
                line.substr(i, lineCommentPrefix_.size()) == lineCommentPrefix_) {
                tokens.push_back(SyntaxToken{i, n - i, TokenKind::Comment});
                break;
            }

            if (line[i] == '"' || line[i] == '\'') {
                const char quote = line[i];
                const std::size_t start = i++;
                while (i < n) {
                    if (line[i] == '\\' && i + 1 < n) {
                        i += 2;
                        continue;
                    }
                    if (line[i] == quote) {
                        ++i;
                        break;
                    }
                    ++i;
                }
                tokens.push_back(SyntaxToken{start, i - start, TokenKind::String});
                continue;
            }

            if (std::isdigit(static_cast<unsigned char>(line[i])) != 0) {
                const std::size_t start = i++;
                while (i < n && (std::isalnum(static_cast<unsigned char>(line[i])) != 0 || line[i] == '.')) {
                    ++i;
                }
                tokens.push_back(SyntaxToken{start, i - start, TokenKind::Number});
                continue;
            }

            if (isIdentStart(line[i])) {
                const std::size_t start = i++;
                while (i < n && isIdentChar(line[i])) {
                    ++i;
                }
                const std::string word(line.substr(start, i - start));
                TokenKind kind = TokenKind::Plain;
                if (keywords_.contains(word)) {
                    kind = TokenKind::Keyword;
                } else if (types_.contains(word)) {
                    kind = TokenKind::Type;
                } else if (i < n && line[i] == '(') {
                    kind = TokenKind::Function;
                }
                tokens.push_back(SyntaxToken{start, i - start, kind});
                continue;
            }

            const std::size_t start = i++;
            while (i < n && !isIdentStart(line[i]) &&
                   std::isdigit(static_cast<unsigned char>(line[i])) == 0 &&
                   line[i] != '"' && line[i] != '\'' &&
                   (lineCommentPrefix_.empty() ||
                    i + lineCommentPrefix_.size() > n ||
                    line.substr(i, lineCommentPrefix_.size()) != lineCommentPrefix_)) {
                ++i;
            }
            tokens.push_back(SyntaxToken{start, i - start, TokenKind::Plain});
        }

        return tokens;
    }

private:
    std::string languageId_;
    std::unordered_set<std::string> keywords_;
    std::unordered_set<std::string> types_;
    std::string lineCommentPrefix_;
    bool supportPreprocessor_{false};
};

}

SyntaxTokenizerRegistry::SyntaxTokenizerRegistry()
    : fallback_(std::make_unique<PlainTextTokenizer>()) {
    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "cpp",
        std::unordered_set<std::string>{
            "alignas", "auto", "break", "case", "catch", "class", "const", "constexpr",
            "continue", "default", "delete", "do", "else", "enum", "explicit", "false",
            "final", "for", "friend", "if", "inline", "namespace", "new", "noexcept",
            "nullptr", "operator", "override", "private", "protected", "public", "return",
            "sizeof", "static", "struct", "switch", "template", "this", "throw", "true",
            "try", "typedef", "typename", "using", "virtual", "while"},
        std::unordered_set<std::string>{
            "bool", "char", "double", "float", "int", "long", "short", "size_t",
            "string", "string_view", "uint32_t", "uint64_t", "vector", "void"},
        "//",
        true));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "java",
        std::unordered_set<std::string>{
            "abstract", "boolean", "break", "case", "catch", "class", "continue",
            "default", "do", "else", "enum", "extends", "false", "final", "finally",
            "for", "if", "implements", "import", "instanceof", "interface", "new",
            "null", "package", "private", "protected", "public", "record", "return",
            "sealed", "static", "super", "switch", "this", "throw", "throws", "true",
            "try", "var", "void", "while"},
        std::unordered_set<std::string>{
            "Boolean", "Byte", "Double", "Float", "Integer", "List", "Long", "Map",
            "Object", "Optional", "Set", "String", "int", "long", "double", "float"},
        "//",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "kotlin",
        std::unordered_set<std::string>{
            "abstract", "as", "break", "by", "catch", "class", "companion", "const",
            "constructor", "continue", "data", "do", "else", "enum", "false", "final",
            "finally", "for", "fun", "if", "import", "in", "init", "interface",
            "internal", "is", "lateinit", "null", "object", "open", "operator",
            "override", "package", "private", "protected", "public", "return", "sealed",
            "super", "suspend", "this", "throw", "true", "try", "val", "var", "when",
            "while"},
        std::unordered_set<std::string>{
            "Any", "Boolean", "Byte", "Char", "Double", "Float", "Int", "List", "Long",
            "Map", "MutableList", "Pair", "Set", "String", "Unit"},
        "//",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "cmake",
        std::unordered_set<std::string>{
            "add_executable", "add_library", "add_subdirectory", "cmake_minimum_required",
            "else", "elseif", "endif", "find_package", "if", "include", "option",
            "project", "set", "target_compile_definitions", "target_compile_options",
            "target_include_directories", "target_link_libraries", "FetchContent_Declare",
            "FetchContent_MakeAvailable"},
        std::unordered_set<std::string>{
            "INTERFACE", "OFF", "ON", "PRIVATE", "PUBLIC", "REQUIRED", "SHARED", "STATIC"},
        "#",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "gradle",
        std::unordered_set<std::string>{
            "api", "application", "compileOnly", "dependencies", "id", "implementation",
            "include", "java", "kotlin", "mavenCentral", "plugins", "repositories",
            "rootProject", "runtimeOnly", "tasks", "testImplementation", "toolchain",
            "val", "var"},
        std::unordered_set<std::string>{
            "JavaLanguageVersion", "KotlinCompile", "Test", "version"},
        "//",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "json",
        std::unordered_set<std::string>{"true", "false", "null"},
        std::unordered_set<std::string>{},
        "",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "python",
        std::unordered_set<std::string>{
            "False", "None", "True", "and", "as", "assert", "async", "await", "break",
            "class", "continue", "def", "del", "elif", "else", "except", "finally",
            "for", "from", "global", "if", "import", "in", "is", "lambda", "match",
            "nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield"},
        std::unordered_set<std::string>{
            "bool", "bytes", "dict", "float", "int", "list", "object", "set", "str", "tuple"},
        "#",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "javascript",
        std::unordered_set<std::string>{
            "async", "await", "break", "case", "catch", "class", "const", "continue",
            "default", "delete", "do", "else", "export", "extends", "false", "finally",
            "for", "from", "function", "if", "import", "in", "instanceof", "let", "new",
            "null", "of", "return", "static", "super", "switch", "this", "throw", "true",
            "try", "typeof", "undefined", "var", "void", "while", "yield"},
        std::unordered_set<std::string>{
            "Array", "Boolean", "Map", "Number", "Object", "Promise", "Set", "String"},
        "//",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "typescript",
        std::unordered_set<std::string>{
            "abstract", "as", "async", "await", "break", "case", "catch", "class", "const",
            "continue", "declare", "default", "do", "else", "enum", "export", "extends",
            "false", "finally", "for", "from", "function", "if", "implements", "import",
            "in", "interface", "is", "keyof", "let", "namespace", "new", "null", "of",
            "private", "protected", "public", "readonly", "return", "static", "super",
            "switch", "this", "throw", "true", "try", "type", "typeof", "undefined",
            "var", "void", "while"},
        std::unordered_set<std::string>{
            "Array", "Map", "Promise", "Record", "Set", "any", "boolean", "never",
            "number", "object", "string", "unknown"},
        "//",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "rust",
        std::unordered_set<std::string>{
            "as", "async", "await", "break", "const", "continue", "crate", "dyn", "else",
            "enum", "extern", "false", "fn", "for", "if", "impl", "in", "let", "loop",
            "match", "mod", "move", "mut", "pub", "ref", "return", "self", "Self", "static",
            "struct", "super", "trait", "true", "type", "unsafe", "use", "where", "while"},
        std::unordered_set<std::string>{
            "Box", "Option", "Result", "String", "Vec", "bool", "char", "f32", "f64",
            "i16", "i32", "i64", "i8", "isize", "str", "u16", "u32", "u64", "u8", "usize"},
        "//",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "go",
        std::unordered_set<std::string>{
            "break", "case", "chan", "const", "continue", "default", "defer", "else",
            "fallthrough", "false", "for", "func", "go", "goto", "if", "import",
            "interface", "map", "nil", "package", "range", "return", "select", "struct",
            "switch", "true", "type", "var"},
        std::unordered_set<std::string>{
            "any", "bool", "byte", "error", "float32", "float64", "int", "int32", "int64",
            "rune", "string", "uint", "uint32", "uint64"},
        "//",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "csharp",
        std::unordered_set<std::string>{
            "abstract", "as", "async", "await", "base", "break", "case", "catch", "class",
            "const", "continue", "default", "do", "else", "enum", "false", "finally",
            "for", "foreach", "if", "in", "interface", "internal", "is", "namespace", "new",
            "null", "out", "override", "private", "protected", "public", "readonly",
            "record", "ref", "return", "sealed", "static", "struct", "switch", "this",
            "throw", "true", "try", "using", "var", "virtual", "void", "while"},
        std::unordered_set<std::string>{
            "Dictionary", "List", "Task", "bool", "byte", "char", "decimal", "double",
            "float", "int", "long", "object", "string"},
        "//",
        true));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "shell",
        std::unordered_set<std::string>{
            "case", "do", "done", "elif", "else", "esac", "export", "fi", "for",
            "function", "if", "in", "local", "return", "set", "then", "until", "while"},
        std::unordered_set<std::string>{"echo", "exit", "printf", "read", "shift", "source", "test"},
        "#",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "yaml",
        std::unordered_set<std::string>{"true", "false", "null", "yes", "no"},
        std::unordered_set<std::string>{},
        "#",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "toml",
        std::unordered_set<std::string>{"true", "false"},
        std::unordered_set<std::string>{},
        "#",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "sql",
        std::unordered_set<std::string>{
            "ALTER", "AND", "AS", "BY", "CREATE", "DELETE", "DROP", "FROM", "GROUP",
            "HAVING", "IN", "INSERT", "INTO", "IS", "JOIN", "LEFT", "LIMIT", "NOT",
            "NULL", "ON", "OR", "ORDER", "PRIMARY", "RIGHT", "SELECT", "SET", "TABLE",
            "UPDATE", "VALUES", "WHERE", "select", "from", "where", "insert", "update",
            "delete", "create", "table", "join", "order", "group", "by"},
        std::unordered_set<std::string>{"BIGINT", "BOOLEAN", "INT", "INTEGER", "TEXT", "TIMESTAMP", "VARCHAR"},
        "--",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "glsl",
        std::unordered_set<std::string>{
            "attribute", "break", "const", "continue", "discard", "do", "else", "false",
            "flat", "for", "if", "in", "inout", "layout", "location", "out", "precision",
            "return", "struct", "true", "uniform", "varying", "while"},
        std::unordered_set<std::string>{
            "bool", "float", "int", "ivec2", "ivec3", "ivec4", "mat2", "mat3", "mat4",
            "sampler2D", "samplerCube", "uint", "vec2", "vec3", "vec4", "void"},
        "//",
        true));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "html",
        std::unordered_set<std::string>{
            "body", "div", "head", "html", "link", "meta", "script", "section", "span", "style", "title"},
        std::unordered_set<std::string>{"class", "href", "id", "rel", "src", "type"},
        "",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "css",
        std::unordered_set<std::string>{
            "background", "border", "color", "display", "flex", "font", "grid", "height",
            "margin", "padding", "position", "width"},
        std::unordered_set<std::string>{"auto", "block", "none", "relative", "absolute", "solid"},
        "//",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "xml",
        std::unordered_set<std::string>{},
        std::unordered_set<std::string>{},
        "",
        false));

    registerTokenizer(std::make_unique<RuleBasedTokenizer>(
        "markdown",
        std::unordered_set<std::string>{},
        std::unordered_set<std::string>{},
        "",
        false));
}

void SyntaxTokenizerRegistry::registerTokenizer(std::unique_ptr<ISyntaxTokenizer> tokenizer) {
    if (!tokenizer) {
        return;
    }
    const std::string id = tokenizer->languageId();
    tokenizers_[id] = std::move(tokenizer);
}

const ISyntaxTokenizer& SyntaxTokenizerRegistry::resolve(const std::string& languageId) const {
    if (const auto it = tokenizers_.find(languageId); it != tokenizers_.end()) {
        return *it->second;
    }
    return *fallback_;
}

}
