#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace {

template <typename T> using Result = std::expected<T, std::string>;
constexpr std::size_t kMaximumFileBytes = 8 * 1024 * 1024;
constexpr std::size_t kMaximumFiles = 10000;

struct Token {
    std::string_view text;
    std::size_t line;
};

struct Diagnostic {
    std::string path;
    std::size_t line;
    std::string code;
    std::string message;
};

struct Contract {
    std::string_view path;
    std::string_view function;
    std::size_t overloads;
};

// This is an explicit change guard, not an inference of which C++ operations can fail.
// Add/change an entry together with the public API's error contract and tests.
constexpr std::array kContracts{
    Contract{"include/glifistore/database.hpp", "parameter", 9},
    Contract{"include/glifistore/database.hpp", "parameters", 1},
    Contract{"include/glifistore/database.hpp", "open", 2},
    Contract{"include/glifistore/database.hpp", "begin_transaction", 1},
    Contract{"include/glifistore/database.hpp", "execute", 4},
    Contract{"include/glifistore/database.hpp", "query", 2},
    Contract{"include/glifistore/database.hpp", "commit", 1},
    Contract{"include/glifistore/database.hpp", "consolidate", 1},
    Contract{"include/glifistore/scalars.hpp", "parse", 3},
    Contract{"include/glifistore/scalars.hpp", "from_parts", 1},
    Contract{"include/glifistore/scalars.hpp", "from_days", 1},
    Contract{"include/glifistore/scalars.hpp", "from_microseconds", 1},
    Contract{"include/glifistore/core/codec.hpp", "checked_add", 1},
    Contract{"include/glifistore/core/codec.hpp", "checked_multiply", 1},
    Contract{"include/glifistore/core/codec.hpp", "read_le", 1},
    Contract{"include/glifistore/core/codec.hpp", "write_le", 1},
    Contract{"include/glifistore/sql/lexer.hpp", "tokenize", 1},
    Contract{"include/glifistore/sql/parser.hpp", "parse", 1},
    Contract{"include/glifistore/storage/page_file.hpp", "open", 1},
    Contract{"include/glifistore/storage/page_file.hpp", "allocate", 1},
    Contract{"include/glifistore/storage/page_file.hpp", "deallocate", 1},
    Contract{"include/glifistore/storage/page_file.hpp", "read", 1},
    Contract{"include/glifistore/storage/page_file.hpp", "write", 1},
    Contract{"include/glifistore/storage/page_file.hpp", "sync", 1},
    Contract{"include/glifistore/storage/snapshot_file.hpp", "open", 1},
    Contract{"include/glifistore/storage/snapshot_file.hpp", "read", 1},
    Contract{"include/glifistore/storage/snapshot_file.hpp", "commit", 1},
    Contract{"include/glifistore/storage/buffer_pool.hpp", "create", 1},
    Contract{"include/glifistore/storage/buffer_pool.hpp", "pin", 1},
    Contract{"include/glifistore/storage/buffer_pool.hpp", "flush", 1},
    Contract{"include/glifistore/storage/buffer_pool.hpp", "invalidate", 1},
    Contract{"include/glifistore/vector.hpp", "valid", 1},
    Contract{"include/glifistore/vector.hpp", "validate", 1},
    Contract{"include/glifistore/types.hpp", "get", 1},
    Contract{"include/glifistore/concurrency/immutable_publication.hpp", "prepare", 1},
    Contract{"include/glifistore/concurrency/immutable_publication.hpp", "snapshot", 1},
    Contract{"include/glifistore/concurrency/parallel_executor.hpp", "create", 1},
    Contract{"include/glifistore/concurrency/parallel_executor.hpp", "parallel_for", 2},
};

bool identifier_start(char character) {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           character == '_';
}

bool identifier_part(char character) {
    return identifier_start(character) || (character >= '0' && character <= '9');
}

bool space(char character) {
    return character == ' ' || character == '\t' || character == '\r' || character == '\n' ||
           character == '\f' || character == '\v';
}

bool starts(std::string_view source, std::size_t offset, std::string_view text) {
    return source.substr(offset).starts_with(text);
}

bool continued_line(std::string_view source, std::size_t begin, std::size_t end) {
    // Treat CRLF and trailing horizontal whitespace consistently, without depending
    // on the host's text-mode newline conversion or preprocessor extensions.
    while (end > begin && space(source[end - 1]) && source[end - 1] != '\n') {
        --end;
    }
    return end > begin && source[end - 1] == '\\';
}

/// Tokenizes only the source forms used by this policy. It is not a C++ parser or preprocessor.
/// Comments and complete ordinary/raw literals are opaque. Include directives are opaque too.
[[nodiscard]] Result<std::vector<Token>> tokenize(std::string_view source) {
    for (std::size_t index = 0; index < source.size(); ++index) {
        if (source[index] == '\r' && (index + 1 == source.size() || source[index + 1] != '\n')) {
            return std::unexpected("source line endings must be LF or CRLF; lone CR is unsupported");
        }
    }
    std::vector<Token> tokens;
    std::size_t offset = 0;
    std::size_t line = 1;
    bool line_start = true;
    auto skip_to = [&](std::size_t end) {
        for (; offset < end; ++offset) {
            if (source[offset] == '\n') {
                ++line;
                line_start = true;
            }
        }
    };
    auto failure = [&](std::string_view reason) {
        return std::unexpected(std::string(reason) + " at line " + std::to_string(line));
    };
    while (offset < source.size()) {
        if (space(source[offset])) {
            skip_to(offset + 1);
            continue;
        }
        if (line_start && source[offset] == '#') {
            std::size_t directive = offset + 1;
            while (directive < source.size() && (source[directive] == ' ' || source[directive] == '\t')) {
                ++directive;
            }
            std::size_t end = directive;
            while (end < source.size() && identifier_part(source[end])) {
                ++end;
            }
            const auto name = source.substr(directive, end - directive);
            if (name == "include" || name == "include_next") {
                const auto newline = source.find('\n', end);
                const auto finish = newline == std::string_view::npos ? source.size() : newline;
                if (continued_line(source, offset, finish)) {
                    return failure("continued include directives are forbidden by source policy");
                }
                skip_to(finish);
                continue;
            }
        }
        if (starts(source, offset, "//")) {
            const auto newline = source.find('\n', offset + 2);
            const auto finish = newline == std::string_view::npos ? source.size() : newline;
            if (continued_line(source, offset, finish)) {
                return failure("continued line comments are forbidden by source policy");
            }
            skip_to(finish);
            continue;
        }
        if (starts(source, offset, "/*")) {
            const auto end = source.find("*/", offset + 2);
            if (end == std::string_view::npos) {
                return failure("unterminated block comment");
            }
            skip_to(end + 2);
            continue;
        }
        line_start = false;
        constexpr std::array raw_prefixes{std::string_view{"u8R\""}, std::string_view{"uR\""},
                                          std::string_view{"UR\""}, std::string_view{"LR\""},
                                          std::string_view{"R\""}};
        bool literal = false;
        for (const auto prefix : raw_prefixes) {
            if (!starts(source, offset, prefix)) {
                continue;
            }
            const auto delimiter_start = offset + prefix.size();
            const auto opening = source.find('(', delimiter_start);
            if (opening == std::string_view::npos || opening - delimiter_start > 16) {
                return failure("invalid raw string delimiter");
            }
            const auto delimiter = source.substr(delimiter_start, opening - delimiter_start);
            for (const auto character : delimiter) {
                if (space(character) || character == ')' || character == '\\') {
                    return failure("invalid raw string delimiter");
                }
            }
            const auto closing = ")" + std::string(delimiter) + "\"";
            const auto end = source.find(closing, opening + 1);
            if (end == std::string_view::npos) {
                return failure("unterminated raw string literal");
            }
            skip_to(end + closing.size());
            literal = true;
            break;
        }
        if (literal) {
            continue;
        }
        constexpr std::array quoted_prefixes{std::string_view{"u8\""}, std::string_view{"u\""},
                                             std::string_view{"U\""},  std::string_view{"L\""},
                                             std::string_view{"\""},   std::string_view{"u8'"},
                                             std::string_view{"u'"},   std::string_view{"U'"},
                                             std::string_view{"L'"},   std::string_view{"'"}};
        for (const auto prefix : quoted_prefixes) {
            if (!starts(source, offset, prefix)) {
                continue;
            }
            const auto quote = prefix.back();
            std::size_t end = offset + prefix.size();
            bool closed = false;
            while (end < source.size()) {
                if (source[end] == '\\') {
                    if (source.size() - end < 2) {
                        return failure("unterminated quoted literal escape");
                    }
                    end += 2;
                } else if (source[end] == quote) {
                    ++end;
                    closed = true;
                    break;
                } else if (source[end] == '\n' || source[end] == '\r') {
                    return failure("newline in ordinary quoted literal");
                } else {
                    ++end;
                }
            }
            if (!closed) {
                return failure("unterminated quoted literal");
            }
            skip_to(end);
            literal = true;
            break;
        }
        if (literal) {
            continue;
        }
        if (source[offset] == '\\') {
            return failure("source escapes or line splices outside literals are forbidden by source policy");
        }
        const auto begin = offset;
        if (identifier_start(source[offset])) {
            do {
                ++offset;
            } while (offset < source.size() && identifier_part(source[offset]));
        } else if (source[offset] >= '0' && source[offset] <= '9') {
            do {
                ++offset;
            } while (offset < source.size() &&
                     (identifier_part(source[offset]) || source[offset] == '.' || source[offset] == '\''));
        } else if (starts(source, offset, "::") || starts(source, offset, "[[") ||
                   starts(source, offset, "]]") || starts(source, offset, "->")) {
            offset += 2;
        } else {
            ++offset;
        }
        tokens.push_back({source.substr(begin, offset - begin), line});
    }
    return tokens;
}

bool has_nodiscard(std::span<const Token> tokens, std::size_t declaration, std::size_t result) {
    for (auto index = declaration; index + 2 < result; ++index) {
        if (tokens[index].text == "[[") {
            for (auto attribute = index + 1; attribute < result; ++attribute) {
                if (tokens[attribute].text == "]]") {
                    break;
                }
                const bool unqualified =
                    tokens[attribute - 1].text == "[[" || tokens[attribute - 1].text == ",";
                if (unqualified && tokens[attribute].text == "nodiscard") {
                    for (auto closing = attribute + 1; closing < result; ++closing) {
                        if (tokens[closing].text == "]]") {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

std::map<std::string_view, std::size_t> expected_functions(std::string_view path,
                                                           std::span<const Token> tokens,
                                                           std::vector<Diagnostic>& diagnostics) {
    std::map<std::string_view, std::size_t> functions;
    std::size_t declaration = 0;
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        const auto text = tokens[index].text;
        if (text == ";" || text == "{" || text == "}") {
            declaration = index + 1;
        }
        const bool result = text == "Result";
        const bool standard_expected = text == "expected" && index >= 2 && tokens[index - 1].text == "::" &&
                                       tokens[index - 2].text == "std";
        if ((!result && !standard_expected) || index + 1 >= tokens.size() || tokens[index + 1].text != "<") {
            continue;
        }
        auto closing = index + 2;
        std::size_t depth = 1;
        for (; closing < tokens.size(); ++closing) {
            if (tokens[closing].text == "<") {
                ++depth;
            } else if (tokens[closing].text == ">" && --depth == 0) {
                break;
            }
        }
        if (closing == tokens.size()) {
            diagnostics.push_back({std::string(path), tokens[index].line, "expected-shape",
                                   "unbalanced explicit Result/std::expected type"});
            continue;
        }
        const auto type_start = standard_expected ? index - 2 : index;
        if (type_start > 0 && tokens[type_start - 1].text == "->") {
            diagnostics.push_back(
                {std::string(path), tokens[index].line, "expected-shape",
                 "fallible functions must declare a leading Result/std::expected return type"});
            continue;
        }
        if (closing + 2 >= tokens.size() || tokens[closing + 1].text.empty() ||
            !identifier_start(tokens[closing + 1].text.front()) || tokens[closing + 2].text != "(") {
            continue; // Includes aliases, members and parameter types, which are not function returns.
        }
        const auto function = tokens[closing + 1].text;
        ++functions[function];
        if (!has_nodiscard(tokens, declaration, index)) {
            diagnostics.push_back({std::string(path), tokens[index].line, "expected-nodiscard",
                                   std::string(function) + " must explicitly declare [[nodiscard]]"});
        }
    }
    return functions;
}

void inspect_banned(std::string_view path, std::span<const Token> tokens,
                    std::vector<Diagnostic>& diagnostics) {
    constexpr std::array symbols{
        std::string_view{"malloc"}, std::string_view{"calloc"},        std::string_view{"realloc"},
        std::string_view{"free"},   std::string_view{"aligned_alloc"}, std::string_view{"exit"},
        std::string_view{"abort"},  std::string_view{"quick_exit"},    std::string_view{"_Exit"}};
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        const auto text = tokens[index].text;
        const bool deleted_member = text == "delete" && index > 0 && index + 1 < tokens.size() &&
                                    tokens[index - 1].text == "=" && tokens[index + 1].text == ";";
        if (text == "new" || (text == "delete" && !deleted_member)) {
            diagnostics.push_back(
                {std::string(path), tokens[index].line, "raw-allocation",
                 "raw new/delete expressions are forbidden; use RAII factories/construct_at"});
        }
        if (std::ranges::find(symbols, text) != symbols.end()) {
            diagnostics.push_back(
                {std::string(path), tokens[index].line, "forbidden-symbol",
                 std::string(text) + " is reserved and forbidden in owned production sources"});
        }
    }
}

bool correct_result_alias(std::span<const Token> tokens) {
    constexpr std::array alias{
        std::string_view{"template"}, std::string_view{"<"},        std::string_view{"typename"},
        std::string_view{"T"},        std::string_view{">"},        std::string_view{"using"},
        std::string_view{"Result"},   std::string_view{"="},        std::string_view{"std"},
        std::string_view{"::"},       std::string_view{"expected"}, std::string_view{"<"},
        std::string_view{"T"},        std::string_view{","},        std::string_view{"Error"},
        std::string_view{">"},        std::string_view{";"}};
    for (std::size_t index = 0; index + alias.size() <= tokens.size(); ++index) {
        bool equal = true;
        for (std::size_t part = 0; part < alias.size(); ++part) {
            if (tokens[index + part].text != alias[part]) {
                equal = false;
                break;
            }
        }
        if (equal) {
            return true;
        }
    }
    return false;
}

void inspect_contracts(std::string_view path, const std::map<std::string_view, std::size_t>& functions,
                       std::span<const Contract> contracts, std::vector<Diagnostic>& diagnostics) {
    for (const auto& contract : contracts) {
        if (contract.path != path) {
            continue;
        }
        const auto found = functions.find(contract.function);
        const auto count = found == functions.end() ? 0 : found->second;
        if (count != contract.overloads) {
            diagnostics.push_back(
                {std::string(path), 1, "expected-contract",
                 std::string(contract.function) + " requires " + std::to_string(contract.overloads) +
                     " explicit expected-returning declarations; found " + std::to_string(count)});
        }
    }
}

[[nodiscard]] Result<std::vector<Diagnostic>> inspect(std::string_view path, std::string_view source,
                                                      bool public_header,
                                                      std::span<const Contract> contracts) {
    const auto tokens = tokenize(source);
    if (!tokens) {
        return std::unexpected(tokens.error());
    }
    std::vector<Diagnostic> diagnostics;
    inspect_banned(path, *tokens, diagnostics);
    if (public_header) {
        const auto functions = expected_functions(path, *tokens, diagnostics);
        inspect_contracts(path, functions, contracts, diagnostics);
    }
    if (path == "include/glifistore/error.hpp" && !correct_result_alias(*tokens)) {
        diagnostics.push_back(
            {std::string(path), 1, "expected-alias", "Result<T> must be exactly std::expected<T, Error>"});
    }
    return diagnostics;
}

[[nodiscard]] Result<std::string> read_file(const std::filesystem::path& path) {
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > kMaximumFileBytes) {
        return std::unexpected("cannot read bounded source file: " + path.generic_string());
    }
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return std::unexpected("cannot open source file: " + path.generic_string());
    }
    std::string source(static_cast<std::size_t>(size), '\0');
    input.read(source.data(), static_cast<std::streamsize>(source.size()));
    if (!input || input.peek() != std::ifstream::traits_type::eof()) {
        return std::unexpected("cannot read stable source file: " + path.generic_string());
    }
    return source;
}

bool cpp_file(const std::filesystem::path& path) {
    constexpr std::array extensions{std::string_view{".hpp"}, std::string_view{".cpp"},
                                    std::string_view{".h"},   std::string_view{".cc"},
                                    std::string_view{".cxx"}, std::string_view{".hxx"}};
    return std::ranges::find(extensions, path.extension().generic_string()) != extensions.end();
}

[[nodiscard]] Result<std::vector<std::string>> source_paths(const std::filesystem::path& root) {
    std::vector<std::string> paths;
    constexpr std::array directories{std::string_view{"include"}, std::string_view{"src"},
                                     std::string_view{"tools"}, std::string_view{"cli"},
                                     std::string_view{"examples"}};
    for (const auto directory : directories) {
        std::error_code error;
        const auto base = root / directory;
        const bool exists = std::filesystem::exists(base, error);
        if (error || (!exists && (directory == "include" || directory == "src"))) {
            return std::unexpected("missing/unreadable source directory: " + base.generic_string());
        }
        if (!exists) {
            continue;
        }
        auto entry = std::filesystem::recursive_directory_iterator(base, error);
        const auto end = std::filesystem::recursive_directory_iterator{};
        while (entry != end && !error) {
            const bool regular = entry->is_regular_file(error);
            if (!error && regular && cpp_file(entry->path())) {
                paths.push_back(entry->path().lexically_relative(root).generic_string());
                if (paths.size() > kMaximumFiles) {
                    return std::unexpected("source inventory exceeds bounded 10000-file limit");
                }
            }
            if (!error) {
                entry.increment(error);
            }
        }
        if (error) {
            return std::unexpected("cannot enumerate source directory: " + base.generic_string());
        }
    }
    std::ranges::sort(paths);
    return paths;
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

void self_test() {
    const auto accepted = inspect("fixture.hpp", R"fixture(
        #include <new>
        /* a leading comment is preprocessing whitespace */ #include <new>
        // new int; delete p; malloc(10); exit(1);
        /* free(p); abort(); */
        const auto ordinary = "new int; delete p; realloc(p, 3)";
        const auto raw = u8R"tag(new int; delete p;
                                std::exit(1);)tag";
        constexpr auto number = 1'000;
        class Owner { Owner(const Owner&) = delete; };
        [[nodiscard]] Result<int> good();
        [[nodiscard("check the error")]] std::expected<int, Error> also_good();
        [[maybe_unused, nodiscard]] Result<int> combined_attributes();
        void argument(Result<int> input);
    )fixture",
                                  true, {});
    require(accepted && accepted->empty(), "valid fixture, literals and deleted members must pass");
    constexpr std::array rejected{
        std::string_view{"auto p = new int;"},
        std::string_view{"delete p;"},
        std::string_view{"delete[] p;"},
        std::string_view{"std::malloc(4);"},
        std::string_view{"calloc(1, 4);"},
        std::string_view{"std::realloc(p, 4);"},
        std::string_view{"std::free(p);"},
        std::string_view{"aligned_alloc(8, 8);"},
        std::string_view{"std::exit(1);"},
        std::string_view{"::abort();"},
        std::string_view{"quick_exit(1);"},
        std::string_view{"_Exit(1);"},
        std::string_view{"(std::malloc)(4);"},
        std::string_view{"auto allocate = &std::malloc;"},
        std::string_view{"Result<int> unchecked();"},
        std::string_view{"std::expected<int, Error> unchecked();"},
        std::string_view{"[[nodiscard]] Result<int> checked(); Result<int> unchecked();"},
        std::string_view{"[[nodiscard]] auto trailing() -> Result<int>;"},
        std::string_view{"#define HIDDEN_ALLOCATION new int"}};
    for (const auto fixture : rejected) {
        const auto result = inspect("fixture.hpp", fixture, true, {});
        require(result && !result->empty(), "negative enforcement fixture must be rejected");
    }
    constexpr std::array contract{Contract{"fixture.hpp", "open", 1}};
    const auto wrong_channel = inspect("fixture.hpp", "[[nodiscard]] bool open();", true, contract);
    require(wrong_channel && wrong_channel->size() == 1 && wrong_channel->front().code == "expected-contract",
            "a known API changed from expected to bool must be rejected");
    const auto valid_channel = inspect("fixture.hpp", "[[nodiscard]] Result<int> open();", true, contract);
    require(valid_channel && valid_channel->empty(), "expected API inventory must accept its contract");
    const auto alias = inspect("include/glifistore/error.hpp",
                               "template <typename T> using Result = std::expected<T, Error>;", true, {});
    require(alias && alias->empty(), "Result must denote the standard expected type");
    const auto wrong_alias = inspect("include/glifistore/error.hpp",
                                     "template <typename T> using Result = std::optional<T>;", true, {});
    require(wrong_alias && wrong_alias->size() == 1, "non-expected Result aliases must be rejected");
    require(!tokenize("R\"tag(unclosed"), "unterminated raw string must fail closed");
    require(!tokenize("/* unclosed"), "unterminated block comment must fail closed");
    require(!tokenize("n\\\new int;"), "line splicing cannot hide a forbidden keyword");
    require(!tokenize("#include <new> \\\r\nnew int;"), "CRLF continued includes must be rejected");
    require(!tokenize("// comment \\\r\nnew int;"), "CRLF continued comments must be rejected");
    require(!tokenize("// comment\rnew int;"), "lone CR cannot hide a forbidden keyword");
    const auto positions = inspect("fixture.hpp", "// hidden new\n\nnew int;", false, {});
    require(positions && positions->size() == 1 && positions->front().line == 3,
            "diagnostic line positions remain stable");
    std::cout << "C++23 policy self-tests passed\n";
}

int check(const std::filesystem::path& root) {
    const auto paths = source_paths(root);
    if (!paths) {
        std::cerr << paths.error() << '\n';
        return 2;
    }
    std::vector<Diagnostic> diagnostics;
    for (const auto& path : *paths) {
        const auto source = read_file(root / path);
        if (!source) {
            std::cerr << source.error() << '\n';
            return 2;
        }
        const bool public_header = path.starts_with("include/glifistore/");
        auto result = inspect(path, *source, public_header, kContracts);
        if (!result) {
            std::cerr << path << ": " << result.error() << '\n';
            return 2;
        }
        diagnostics.insert(diagnostics.end(), std::make_move_iterator(result->begin()),
                           std::make_move_iterator(result->end()));
    }
    for (const auto& contract : kContracts) {
        if (!std::ranges::binary_search(*paths, contract.path)) {
            diagnostics.push_back({std::string(contract.path), 1, "expected-contract",
                                   "required public API header is missing from the source inventory"});
        }
    }
    std::ranges::sort(diagnostics, [](const auto& left, const auto& right) {
        return std::tie(left.path, left.line, left.code, left.message) <
               std::tie(right.path, right.line, right.code, right.message);
    });
    for (const auto& diagnostic : diagnostics) {
        std::cerr << diagnostic.path << ':' << diagnostic.line << ": " << diagnostic.code << ": "
                  << diagnostic.message << '\n';
    }
    if (!diagnostics.empty()) {
        return 1;
    }
    std::cout << "C++23 scoped policy passed: " << paths->size() << " owned source files\n";
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
            self_test();
            return 0;
        }
        if (argc == 2) {
            return check(std::filesystem::path(argv[1]));
        }
        std::cerr << "usage: glifistore_cpp23_policy <repository-root> | --self-test\n";
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "C++23 policy tool failure: " << error.what() << '\n';
        return 2;
    }
}
