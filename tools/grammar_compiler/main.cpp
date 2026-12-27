// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "../staged_output.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <ranges>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
struct Symbol {
    bool terminal;
    std::string name;
    std::size_t rule = 0;
};

using Sequence = std::vector<Symbol>;

struct Rule {
    std::string name;
    std::vector<Sequence> alternatives;
};

struct Token {
    enum class Kind { identifier, terminal, punctuation, end };
    Kind kind;
    std::string text;
    std::size_t offset;
};

/// Reports a grammar diagnostic at the original source offset.
[[noreturn]] void error(std::string message, std::size_t offset) {
    throw std::runtime_error(std::move(message) + " at byte " + std::to_string(offset));
}

/// Scans the grammar into identifiers, literals and punctuation with source offsets.
std::vector<Token> tokenize(std::string_view source) {
    if (source.size() > 1024 * 1024) {
        throw std::runtime_error("grammar exceeds 1 MiB limit");
    }
    std::vector<Token> tokens;
    std::size_t cursor = 0;
    while (cursor < source.size()) {
        if (tokens.size() >= 65536) {
            error("grammar exceeds token limit", cursor);
        }
        const char character = source[cursor];
        if (std::isspace(static_cast<unsigned char>(character)) != 0) {
            ++cursor;
            continue;
        }
        if (source.substr(cursor, 2) == "(*") {
            const auto close = source.find("*)", cursor + 2);
            if (close == std::string_view::npos) {
                error("unterminated EBNF comment", cursor);
            }
            cursor = close + 2;
            continue;
        }
        const auto start = cursor;
        if (std::isalpha(static_cast<unsigned char>(character)) != 0 || character == '_') {
            while (++cursor < source.size() &&
                   (std::isalnum(static_cast<unsigned char>(source[cursor])) != 0 || source[cursor] == '_')) {
            }
            tokens.push_back(
                {Token::Kind::identifier, std::string(source.substr(start, cursor - start)), start});
        } else if (character == '\'' || character == '"') {
            ++cursor;
            std::string terminal;
            bool closed = false;
            while (cursor < source.size()) {
                char value = source[cursor++];
                if (value == character) {
                    closed = true;
                    break;
                }
                if (value == '\\') {
                    if (cursor == source.size()) {
                        error("unterminated terminal escape", start);
                    }
                    value = source[cursor++];
                    if (value == 'n') {
                        value = '\n';
                    } else if (value == 't') {
                        value = '\t';
                    } else if (value != '\\' && value != '\'' && value != '"') {
                        error("unsupported terminal escape", cursor - 1);
                    }
                }
                terminal += value;
            }
            if (!closed || terminal.empty() || terminal == "$end") {
                error("invalid, empty or unterminated terminal", start);
            }
            tokens.push_back({Token::Kind::terminal, std::move(terminal), start});
        } else if (std::string_view("=;|()[]{}").find(character) != std::string_view::npos) {
            ++cursor;
            tokens.push_back({Token::Kind::punctuation, std::string(1, character), start});
        } else {
            error("invalid EBNF character", cursor);
        }
    }
    tokens.push_back({Token::Kind::end, {}, source.size()});
    return tokens;
}

class GrammarParser {
  public:
    /// Tokenizes the source and borrows the shared rule-name index.
    GrammarParser(std::string_view source, std::map<std::string, std::size_t>& indices)
        : tokens_(tokenize(source)), indices_(indices) {}

    /// Parses complete named productions and checks the entry rule.
    std::vector<Rule> run() {
        while (current().kind != Token::Kind::end) {
            if (current().kind != Token::Kind::identifier || current().text.starts_with("_ebnf_")) {
                error("expected production name (prefix _ebnf_ is reserved)", current().offset);
            }
            auto name = current().text;
            ++cursor_;
            expect("=");
            const auto index = add_rule(name, {});
            auto alternatives = choice();
            expect(";");
            rules_[index].alternatives = std::move(alternatives);
        }
        if (rules_.empty()) {
            throw std::runtime_error("grammar contains no productions");
        }
        return std::move(rules_);
    }

  private:
    /// Borrows the token at the grammar cursor.
    const Token& current() const {
        return tokens_[cursor_];
    }

    /// Consumes the current token when its spelling matches.
    bool take(std::string_view token) {
        if (current().kind == Token::Kind::punctuation && current().text == token) {
            ++cursor_;
            return true;
        }
        return false;
    }

    /// Requires a grammar token and reports its source offset on failure.
    void expect(std::string_view token) {
        if (!take(token)) {
            error("expected '" + std::string(token) + "'", current().offset);
        }
    }

    /// Registers one production and rejects a duplicate rule name.
    std::size_t add_rule(std::string name, std::vector<Sequence> alternatives) {
        if (rules_.size() >= 2048) {
            error("grammar exceeds 2048 expanded productions", current().offset);
        }
        if (!indices_.emplace(name, rules_.size()).second) {
            error("duplicate production '" + name + "'", current().offset);
        }
        rules_.push_back({std::move(name), std::move(alternatives)});
        return rules_.size() - 1;
    }

    /// Parses each sequence in a grammar choice until the enclosing delimiter.
    std::vector<Sequence> choice() {
        if (++depth_ > 128) {
            error("grammar nesting exceeds 128", current().offset);
        }
        std::vector<Sequence> alternatives;
        do {
            Sequence sequence;
            while (current().kind == Token::Kind::identifier || current().kind == Token::Kind::terminal ||
                   current().text == "(" || current().text == "[" || current().text == "{") {
                sequence.push_back(atom());
            }
            alternatives.push_back(std::move(sequence));
        } while (take("|"));
        --depth_;
        return alternatives;
    }

    /// Parses a symbol or lowers an EBNF group into an internal production.
    Symbol atom() {
        if (current().kind == Token::Kind::identifier || current().kind == Token::Kind::terminal) {
            Symbol symbol{current().kind == Token::Kind::terminal, current().text};
            ++cursor_;
            return symbol;
        }
        const auto opening = current().text;
        ++cursor_;
        auto alternatives = choice();
        expect(opening == "(" ? ")" : opening == "[" ? "]" : "}");
        const auto name = "_ebnf_" + std::to_string(synthetic_count_++);
        if (opening == "[") {
            alternatives.emplace_back();
        } else if (opening == "{") {
            for (auto& sequence : alternatives) {
                sequence.push_back({false, name});
            }
            alternatives.emplace_back();
        }
        add_rule(name, std::move(alternatives));
        return {false, name};
    }

    std::vector<Token> tokens_;
    std::map<std::string, std::size_t>& indices_;
    std::vector<Rule> rules_;
    std::size_t cursor_ = 0;
    std::size_t synthetic_count_ = 0;
    std::size_t depth_ = 0;
};

struct SequenceFirst {
    std::set<std::string> terminals;
    bool nullable = true;

    /// Append the next factor of a prefix that can still be empty.
    void append(const std::set<std::string>& next, bool next_nullable) {
        assert(nullable);
        terminals.insert(next.begin(), next.end());
        nullable = next_nullable;
    }

    /// Prepend a nonterminal, retaining suffix terminals only through a nullable symbol.
    void prepend(const std::set<std::string>& first, bool prefix_nullable) {
        if (!prefix_nullable) {
            terminals.clear();
            nullable = false;
        }
        terminals.insert(first.begin(), first.end());
    }

    /// A leading terminal determines the complete FIRST set of its suffix.
    void prepend_terminal(const std::string& terminal) {
        terminals.clear();
        terminals.insert(terminal);
        nullable = false;
    }
};

struct Analysis {
    std::vector<Rule> rules;
    std::vector<bool> nullable;
    std::vector<std::set<std::string>> first;
    std::vector<std::set<std::string>> follow;

    /// Unions FIRST terminals through the nullable prefix of a sequence.
    [[nodiscard]] SequenceFirst sequence_first(std::span<const Symbol> sequence) const {
        SequenceFirst result;
        for (const auto& symbol : sequence) {
            if (symbol.terminal) {
                result.terminals.insert(symbol.name);
                result.nullable = false;
                break;
            }
            const auto index = symbol.rule;
            result.append(first[index], nullable[index]);
            if (!result.nullable) {
                break;
            }
        }
        return result;
    }

    /// Adds FOLLOW terminals to a prediction set when the sequence can be empty.
    std::set<std::string> predict(std::size_t rule, const Sequence& sequence) const {
        auto result = sequence_first(sequence);
        if (result.nullable) {
            result.terminals.insert(follow[rule].begin(), follow[rule].end());
        }
        return std::move(result.terminals);
    }
};

using Dependencies = std::vector<std::vector<std::size_t>>;
constexpr std::size_t kAnalysisBudget = 16 * 1024 * 1024;
constexpr std::size_t kFactOverheadWeight = 64;

/// Computes nullable rules by advancing a worklist as dependencies become nullable.
void find_nullable_rules(Analysis& analysis) {
    struct Pending {
        std::size_t parent;
        std::size_t remaining;
    };

    Dependencies dependents(analysis.rules.size());
    std::vector<Pending> pending;
    std::vector<std::size_t> ready;
    auto admit = [&](std::size_t rule) {
        if (!analysis.nullable[rule]) {
            analysis.nullable[rule] = true;
            ready.push_back(rule);
        }
    };
    for (std::size_t parent = 0; parent < analysis.rules.size(); ++parent) {
        for (const auto& sequence : analysis.rules[parent].alternatives) {
            if (sequence.empty()) {
                admit(parent);
                continue;
            }
            if (std::ranges::any_of(sequence, &Symbol::terminal)) {
                continue;
            }
            for (const auto& symbol : sequence) {
                dependents[symbol.rule].push_back(pending.size());
            }
            pending.push_back({parent, sequence.size()});
        }
    }
    for (std::size_t position = 0; position < ready.size(); ++position) {
        for (const auto dependency : dependents[ready[position]]) {
            auto& alternative = pending[dependency];
            if (--alternative.remaining == 0) {
                admit(alternative.parent);
            }
        }
    }
}

class SetPropagation {
  public:
    /// Binds destination sets to the shared propagation work budget.
    SetPropagation(std::vector<std::set<std::string>>& sets, std::size_t& remaining)
        : sets_(sets), remaining_(remaining), dependents_(sets.size()) {}

    /// Inserts a new terminal once and queues propagation to dependent rules.
    void add(std::size_t rule, const std::string& terminal) {
        auto& set = sets_[rule];
        const auto position = set.lower_bound(terminal);
        if (position != set.end() && *position == terminal) {
            return;
        }
        const auto weight = kFactOverheadWeight + terminal.size();
        if (weight > remaining_) {
            throw std::runtime_error("grammar exceeds FIRST/FOLLOW fact budget");
        }
        const auto inserted = set.emplace_hint(position, terminal);
        ready_.emplace_back(rule, &*inserted);
        remaining_ -= weight;
    }

    /// Records a dependency edge for later terminal propagation.
    void connect(std::size_t source, std::size_t target) {
        if (source != target) {
            dependents_[source].push_back(target);
        }
    }

    /// Propagates queued terminals along dependencies until the worklist is empty.
    void run() {
        while (!ready_.empty()) {
            const auto [source, terminal] = ready_.front();
            ready_.pop_front();
            for (const auto target : dependents_[source]) {
                add(target, *terminal);
            }
        }
    }

  private:
    std::vector<std::set<std::string>>& sets_;
    std::size_t& remaining_;
    Dependencies dependents_;
    std::deque<std::pair<std::size_t, const std::string*>> ready_;
};

/// Seeds FIRST sets and links the terminals of successive nullable symbols.
void find_first_sets(Analysis& analysis, std::size_t& budget) {
    SetPropagation facts(analysis.first, budget);
    for (std::size_t parent = 0; parent < analysis.rules.size(); ++parent) {
        for (const auto& sequence : analysis.rules[parent].alternatives) {
            for (const auto& symbol : sequence) {
                if (symbol.terminal) {
                    facts.add(parent, symbol.name);
                    break;
                }
                const auto source = symbol.rule;
                facts.connect(source, parent);
                if (!analysis.nullable[source]) {
                    break;
                }
            }
        }
    }
    facts.run();
}

/// Seeds FOLLOW sets from suffix FIRST sets and propagates through nullable suffixes.
void find_follow_sets(Analysis& analysis, std::size_t& budget) {
    SetPropagation facts(analysis.follow, budget);
    facts.add(0, "$end");
    for (std::size_t parent = 0; parent < analysis.rules.size(); ++parent) {
        for (const auto& sequence : analysis.rules[parent].alternatives) {
            SequenceFirst suffix;
            for (auto symbol = sequence.rbegin(); symbol != sequence.rend(); ++symbol) {
                if (symbol->terminal) {
                    suffix.prepend_terminal(symbol->name);
                    continue;
                }
                const auto target = symbol->rule;
                for (const auto& terminal : suffix.terminals) {
                    facts.add(target, terminal);
                }
                if (suffix.nullable) {
                    facts.connect(parent, target);
                }
                suffix.prepend(analysis.first[target], analysis.nullable[target]);
            }
        }
    }
    facts.run();
}

/// Links grammar references, solves analysis sets and detects conflicting predictions.
Analysis analyze(std::string_view source) {
    Analysis analysis;
    std::map<std::string, std::size_t> indices;
    analysis.rules = GrammarParser(source, indices).run();
    const auto count = analysis.rules.size();
    analysis.nullable.resize(count, false);
    analysis.first.resize(count);
    analysis.follow.resize(count);
    for (auto& rule : analysis.rules) {
        for (auto& sequence : rule.alternatives) {
            for (auto& symbol : sequence) {
                if (symbol.terminal) {
                    continue;
                }
                const auto found = indices.find(symbol.name);
                if (found == indices.end()) {
                    throw std::runtime_error("undefined production '" + symbol.name + "'");
                }
                symbol.rule = found->second;
            }
        }
    }
    find_nullable_rules(analysis);
    auto budget = kAnalysisBudget;
    find_first_sets(analysis, budget);
    find_follow_sets(analysis, budget);
    std::vector<int> colors(count, 0);
    std::function<void(std::size_t)> visit = [&](std::size_t index) {
        if (colors[index] == 1) {
            throw std::runtime_error("left recursion through production '" + analysis.rules[index].name +
                                     "'");
        }
        if (colors[index] == 2) {
            return;
        }
        colors[index] = 1;
        for (const auto& sequence : analysis.rules[index].alternatives) {
            for (const auto& symbol : sequence) {
                if (symbol.terminal) {
                    break;
                }
                const auto target = symbol.rule;
                visit(target);
                if (!analysis.nullable[target]) {
                    break;
                }
            }
        }
        colors[index] = 2;
    };
    for (std::size_t index = 0; index < count; ++index) {
        visit(index);
        std::set<std::string> seen;
        for (const auto& sequence : analysis.rules[index].alternatives) {
            for (const auto& terminal : analysis.predict(index, sequence)) {
                if (!seen.insert(terminal).second) {
                    throw std::runtime_error("LL(1) conflict in production '" + analysis.rules[index].name +
                                             "' on token '" + terminal + "'");
                }
            }
        }
        if (analysis.first[index].empty() && !analysis.nullable[index]) {
            throw std::runtime_error("unproductive production '" + analysis.rules[index].name + "'");
        }
    }
    return analysis;
}

/// Escapes terminal text for deterministic C++ source emission.
std::string quote(std::string_view text) {
    std::string result = "\"";
    for (const char source_character : text) {
        const auto character = static_cast<unsigned char>(source_character);
        if (character == '\\' || character == '"') {
            result += '\\';
            result += static_cast<char>(character);
        } else if (character == '\n') {
            result += "\\n";
        } else if (character == '\t') {
            result += "\\t";
        } else if (character < 32 || character >= 127) {
            throw std::runtime_error("code generation supports printable ASCII terminals, newline and tab");
        } else {
            result += static_cast<char>(character);
        }
    }
    result += '"';
    return result;
}

/// Writes a sorted terminal set as a generated array.
void write_array(std::ostream& output, std::string_view name, const std::set<std::string>& values) {
    output << "inline constexpr std::array<std::string_view, " << values.size() << "> " << name << " = {";
    for (const auto& value : values) {
        output << quote(value) << ',';
    }
    output << "};\n";
}

/// Emits the checked grammar metadata and terminal tables used by the parser.
void generate(const Analysis& analysis, std::ostream& output) {
    output << "// SPDX-FileCopyrightText: 2026 GlifiStore contributors\n"
              "// SPDX-License-Identifier: BSD-3-Clause\n\n"
              "// Generated by the GlifiStore C++23 EBNF compiler. Do not edit.\n#pragma once\n"
              "#include <algorithm>\n#include <array>\n#include <cstddef>\n#include <span>\n#include "
              "<string_view>\n"
              "namespace glifistore::sql::generated {\n";
    std::set<std::string> keywords;
    for (const auto& rule : analysis.rules) {
        for (const auto& sequence : rule.alternatives) {
            for (const auto& symbol : sequence) {
                if (symbol.terminal && symbol.name != "identifier" && symbol.name != "number" &&
                    symbol.name != "string" &&
                    std::isalpha(static_cast<unsigned char>(symbol.name.front())) != 0) {
                    keywords.insert(symbol.name);
                }
            }
        }
    }
    write_array(output, "reserved_keywords", keywords);
    output << "inline bool is_reserved_keyword(std::string_view value) {\n"
              "return std::ranges::binary_search(reserved_keywords, value);\n}\n"
              "struct RuleMetadata { std::string_view name; bool nullable; "
              "std::span<const std::string_view> first; std::span<const std::string_view> follow; };\n";
    for (std::size_t index = 0; index < analysis.rules.size(); ++index) {
        write_array(output, "first_" + std::to_string(index), analysis.first[index]);
        write_array(output, "follow_" + std::to_string(index), analysis.follow[index]);
    }
    output << "inline constexpr std::array<RuleMetadata, " << analysis.rules.size() << "> rules = {{\n";
    for (std::size_t index = 0; index < analysis.rules.size(); ++index) {
        output << '{' << quote(analysis.rules[index].name) << ','
               << (analysis.nullable[index] ? "true" : "false") << ", first_" << index << ", follow_" << index
               << "},\n";
    }
    output << "}};\nstruct ParseState { std::span<const std::string_view> tokens; "
              "std::size_t cursor = 0; std::size_t depth = 0;\n"
              "std::string_view lookahead() const { return cursor == tokens.size() ? \"$end\" : "
              "tokens[cursor]; }\n"
              "bool accept(std::string_view terminal) { if (cursor < tokens.size() && tokens[cursor] == "
              "terminal) "
              "{ ++cursor; return true; } return false; }\n};\n";
    for (std::size_t index = 0; index < analysis.rules.size(); ++index) {
        output << "inline bool parse_" << index << "(ParseState& state);\n";
    }
    for (std::size_t index = 0; index < analysis.rules.size(); ++index) {
        output << "inline bool parse_" << index << "(ParseState& state) {\n"
               << "if (state.depth >= 128) { return false; } ++state.depth;\n";
        for (const auto& sequence : analysis.rules[index].alternatives) {
            const auto predict = analysis.predict(index, sequence);
            if (predict.empty()) {
                continue;
            }
            output << "if (";
            bool first = true;
            for (const auto& terminal : predict) {
                if (!first) {
                    output << " || ";
                }
                first = false;
                output << "state.lookahead() == " << quote(terminal);
            }
            output << ") { const bool result = true";
            for (const auto& symbol : sequence) {
                if (symbol.terminal) {
                    output << " && state.accept(" << quote(symbol.name) << ')';
                } else {
                    output << " && parse_" << symbol.rule << "(state)";
                }
            }
            output << "; --state.depth; return result; }\n";
        }
        output << "--state.depth; return false;\n}\n";
    }
    output << "inline bool recognize(std::span<const std::string_view> tokens) {\n"
              "if (tokens.size() > 65536) { return false; } ParseState state{tokens}; "
              "return parse_0(state) && state.cursor == tokens.size();\n}\n"
              "} // namespace glifistore::sql::generated\n";
}

/// Checks both composition directions on every word of up to four factors.
void sequence_first_self_test() {
    Analysis facts;
    facts.nullable = {true, true, false};
    facts.first = {{}, {"a", "b"}, {"b", "c"}};
    const std::array alphabet{Symbol{false, {}, 0}, Symbol{false, {}, 1}, Symbol{false, {}, 2},
                              Symbol{true, "d", 0}};
    std::array<Symbol, 4> symbols{};
    std::size_t cases = 1;
    for (std::size_t length = 0; length <= symbols.size(); ++length) {
        const auto word = std::span{symbols}.first(length);
        for (std::size_t pattern = 0; pattern < cases; ++pattern) {
            auto remaining = pattern;
            for (auto& symbol : word) {
                symbol = alphabet[remaining % alphabet.size()];
                remaining /= alphabet.size();
            }
            std::set<std::string> expected;
            bool nullable = true;
            for (const auto& symbol : word) {
                if (symbol.terminal) {
                    expected.insert(symbol.name);
                    nullable = false;
                    break;
                }
                for (const auto& terminal : facts.first[symbol.rule]) {
                    expected.insert(terminal);
                }
                if (!facts.nullable[symbol.rule]) {
                    nullable = false;
                    break;
                }
            }
            const auto prefix = facts.sequence_first(word);
            SequenceFirst suffix;
            for (const auto& symbol : word | std::views::reverse) {
                if (symbol.terminal) {
                    suffix.prepend_terminal(symbol.name);
                } else {
                    suffix.prepend(facts.first[symbol.rule], facts.nullable[symbol.rule]);
                }
            }
            if (prefix.nullable != nullable || suffix.nullable != nullable || prefix.terminals != expected ||
                suffix.terminals != expected) {
                throw std::runtime_error("FIRST sequence composition self-test failed");
            }
        }
        cases *= alphabet.size();
    }
}

/// Exercises grammar lowering, propagation and rejected productions.
void self_test() {
    sequence_first_self_test();
    const auto example = analyze("start = [\"x\"] tail ; tail = {\"z\"} \"y\" ;");
    if (example.nullable[0] || !example.first[0].contains("x") || !example.first[0].contains("y") ||
        !example.first[0].contains("z") || !example.follow[0].contains("$end")) {
        throw std::runtime_error("FIRST/FOLLOW/NULLABLE self-test failed");
    }
    const auto nullable = analyze(R"(start = a a a "end" ; a = b ; b = ;)");
    if (!nullable.nullable[1] || !nullable.nullable[2] || nullable.first[0] != std::set<std::string>{"end"} ||
        nullable.follow[1] != std::set<std::string>{"end"} ||
        nullable.follow[2] != std::set<std::string>{"end"}) {
        throw std::runtime_error("repeated nullable dependency self-test failed");
    }
    std::vector<std::set<std::string>> sets(2);
    std::size_t budget = kFactOverheadWeight + 1;
    SetPropagation facts(sets, budget);
    facts.add(0, "x");
    facts.add(0, "x");
    facts.connect(0, 1);
    bool budget_rejected = false;
    try {
        facts.run();
    } catch (const std::runtime_error& failure) {
        budget_rejected = std::string_view(failure.what()) == "grammar exceeds FIRST/FOLLOW fact budget";
    }
    if (!budget_rejected || budget != 0 || !sets[1].empty()) {
        throw std::runtime_error("FIRST/FOLLOW fact budget self-test failed");
    }
    const std::array invalid = {"start = \"x\" | \"x\" ;", "start = start \"x\" ;", "start = missing ;",
                                "start = [\"x\"] \"x\" ;", "start = {[\"x\"]} ;",   "start = (\"x\" ;"};
    for (const auto* source : invalid) {
        bool rejected = false;
        try {
            static_cast<void>(analyze(source));
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        if (!rejected) {
            throw std::runtime_error("invalid grammar was accepted in self-test");
        }
    }
    std::cout << "grammar compiler self-tests passed\n";
}

/// Reads a grammar source under the compiler's input-size limit.
std::string read_source(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("cannot open grammar: " + path.string());
    }
    std::string source;
    std::array<char, 4096> buffer{};
    while (input.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || input.gcount() > 0) {
        source.append(buffer.data(), static_cast<std::size_t>(input.gcount()));
        if (source.size() > 1024 * 1024) {
            throw std::runtime_error("grammar exceeds 1 MiB limit");
        }
    }
    if (!input.eof()) {
        throw std::runtime_error("failed while reading grammar");
    }
    return source;
}
} // namespace

/// Runs the self-test or compiles a bounded grammar into a generated header.
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
            self_test();
            return 0;
        }
        if (argc != 3) {
            std::cerr << "usage: glifistore_grammar_compiler <grammar.ebnf> <output.hpp>\n"
                         "       glifistore_grammar_compiler --check <grammar.ebnf>\n"
                         "       glifistore_grammar_compiler --self-test\n";
            return 2;
        }
        if (std::string_view(argv[1]) == "--check") {
            const auto analysis = analyze(read_source(argv[2]));
            std::cout << analysis.rules.size() << " LL(1) productions validated\n";
            return 0;
        }
        const auto analysis = analyze(read_source(argv[1]));
        std::ostringstream generated;
        generate(analysis, generated);
        if (!generated) {
            throw std::runtime_error("cannot generate complete grammar header");
        }
        const std::filesystem::path output_path(argv[2]);
        if (!output_path.parent_path().empty()) {
            std::filesystem::create_directories(output_path.parent_path());
        }
        glifistore::tooling::publish_file(
            output_path, generated.view(),
            "generated header destination must be absent or a regular file entry");
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << "grammar: " << failure.what() << '\n';
        return 1;
    }
}
