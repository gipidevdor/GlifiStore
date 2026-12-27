// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <locale>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t kMaximumInputBytes = 1024 * 1024;
constexpr std::size_t kMaximumNodes = 100000;
constexpr std::size_t kMaximumDepth = 128;
constexpr std::size_t kMaximumAttributeBytes = 4096;

/// Recognizes XML's permitted whitespace bytes.
bool xml_space(char character) {
    return character == ' ' || character == '\t' || character == '\r' || character == '\n';
}

/// Recognizes a valid initial character in the admitted XML name subset.
bool name_start(char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           character == '_';
}

/// Extends XML names with the additional admitted continuation characters.
bool name_part(char character) {
    return name_start(character) || (character >= '0' && character <= '9') || character == '-' ||
           character == '.' || character == ':';
}

/// Checks a decoded scalar against XML's permitted character ranges.
bool xml_character(std::uint32_t codepoint) {
    return codepoint == 9 || codepoint == 10 || codepoint == 13 ||
           (codepoint >= 0x20 && codepoint <= 0xd7ff) || (codepoint >= 0xe000 && codepoint <= 0xfffd) ||
           (codepoint >= 0x10000 && codepoint <= 0x10ffff);
}

/// Encodes one checked scalar into its canonical UTF-8 bytes.
void append_utf8(std::string& output, std::uint32_t codepoint) {
    if (codepoint < 0x80) {
        output += static_cast<char>(codepoint);
    } else if (codepoint < 0x800) {
        output += static_cast<char>(0xc0U | (codepoint >> 6));
        output += static_cast<char>(0x80U | (codepoint & 0x3fU));
    } else if (codepoint < 0x10000) {
        output += static_cast<char>(0xe0U | (codepoint >> 12));
        output += static_cast<char>(0x80U | ((codepoint >> 6) & 0x3fU));
        output += static_cast<char>(0x80U | (codepoint & 0x3fU));
    } else {
        output += static_cast<char>(0xf0U | (codepoint >> 18));
        output += static_cast<char>(0x80U | ((codepoint >> 12) & 0x3fU));
        output += static_cast<char>(0x80U | ((codepoint >> 6) & 0x3fU));
        output += static_cast<char>(0x80U | (codepoint & 0x3fU));
    }
}

/// Checks UTF-8 length, continuation bytes and XML scalar admission before parsing.
void validate_utf8(std::string_view input) {
    for (std::size_t offset = 0; offset < input.size();) {
        const auto first = static_cast<unsigned char>(input[offset++]);
        std::uint32_t codepoint = first;
        std::size_t continuation = 0;
        std::uint32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) {
            codepoint = first & 0x1fU;
            continuation = 1;
            minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            codepoint = first & 0x0fU;
            continuation = 2;
            minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            codepoint = first & 0x07U;
            continuation = 3;
            minimum = 0x10000;
        } else if (first >= 0x80) {
            throw std::runtime_error("invalid UTF-8 leading byte");
        }
        if (continuation > input.size() - offset) {
            throw std::runtime_error("truncated UTF-8 sequence");
        }
        for (std::size_t index = 0; index < continuation; ++index) {
            const auto byte = static_cast<unsigned char>(input[offset++]);
            if ((byte & 0xc0U) != 0x80U) {
                throw std::runtime_error("invalid UTF-8 continuation byte");
            }
            codepoint = (codepoint << 6) | (byte & 0x3fU);
        }
        if (codepoint < minimum || !xml_character(codepoint)) {
            throw std::runtime_error("invalid XML character or noncanonical UTF-8 sequence");
        }
    }
}

struct Reference {
    std::string name;
    std::string part;
    std::string standard;

    /// Orders reference coordinates lexicographically for deterministic inventory output.
    bool operator<(const Reference& other) const {
        return std::tie(name, part, standard) < std::tie(other.name, other.part, other.standard);
    }
};

struct Inventory {
    std::set<std::string> definitions;
    std::map<Reference, std::size_t> references;
    std::map<std::string, std::size_t> semantic_rules;
    std::map<Reference, std::size_t> imported_alternatives;
    std::size_t reference_count = 0;
    std::size_t semantic_rule_count = 0;
    std::size_t imported_alternative_count = 0;
    std::size_t predicative_definitions = 0;
};

using Attributes = std::map<std::string, std::string>;

enum class NodeKind : std::size_t {
    grammar,
    definition,
    body,
    alternative,
    reference,
    delegated_alternatives,
    optional,
    group,
    repeat_marker,
    terminal,
    keyword,
    json_keyword,
    bold_text,
    syntax_rules,
    opaque_text,
};

constexpr auto kVocabulary = std::to_array<std::pair<std::string_view, std::string_view>>({
    {"grammar", "grammar"},
    {"BNFdef", "definition"},
    {"rhs", "body"},
    {"alt", "alternative"},
    {"BNF", "reference"},
    {"allAltsFrom", "delegated_alternatives"},
    {"opt", "optional"},
    {"group", "group"},
    {"repeat", "repeat_marker"},
    {"terminalsymbol", "terminal"},
    {"kw", "keyword"},
    {"sjkw", "json_keyword"},
    {"bold", "bold_text"},
    {"seeTheRules", "syntax_rules"},
    {"", "opaque_text"},
});

static_assert(kVocabulary.size() == static_cast<std::size_t>(NodeKind::opaque_text) + 1);

/// Maps an admitted grammar element name to its IR node kind.
std::optional<NodeKind> node_kind(std::string_view tag) {
    for (std::size_t ordinal = 0; ordinal < kVocabulary.size() - 1; ++ordinal) {
        if (kVocabulary[ordinal].first == tag) {
            return static_cast<NodeKind>(ordinal);
        }
    }
    return std::nullopt;
}

struct Node {
    NodeKind kind;
    std::size_t parent;
    std::size_t begin;
    std::size_t end;
    Attributes attributes;
    std::string text;
};

/// This is a bounded reader for the ISO artifact vocabulary, not a general XML/DTD processor.
/// DTD declarations never alter parsing rules and no resource resolver or entity table exists.
class Reader {
  public:
    /// Binds the XML cursor to the input and optional structure output.
    explicit Reader(std::string_view input, std::vector<Node>* structure = nullptr)
        : input_(input), structure_(structure) {
        if (input.size() > kMaximumInputBytes) {
            fail("XML input exceeds 1 MiB limit");
        }
        validate_utf8(input);
    }

    /// Reads the prolog, one grammar tree and the allowed trailing contents.
    Inventory parse() {
        if (input_.starts_with("\xef\xbb\xbf")) {
            offset_ = 3;
        }
        if (starts("<?xml")) {
            declaration();
        }
        miscellaneous();
        if (starts("<!DOCTYPE")) {
            doctype();
            miscellaneous();
        }
        if (!starts("<grammar") || (offset_ + 8 < input_.size() && name_part(input_[offset_ + 8]))) {
            fail("expected grammar document element");
        }
        element({}, {}, 0, 0);
        miscellaneous();
        if (offset_ != input_.size()) {
            fail("unexpected trailing XML input");
        }
        return std::move(inventory_);
    }

  private:
    /// Reports the current XML byte offset with a checked parsing diagnostic.
    [[noreturn]] void fail(std::string_view message) const {
        throw std::runtime_error(std::string(message) + " at byte " + std::to_string(offset_));
    }

    /// Tests the remaining input for the requested token prefix.
    bool starts(std::string_view value) const {
        return input_.substr(offset_).starts_with(value);
    }

    /// Advances the XML cursor only when the token prefix matches.
    bool take(std::string_view value) {
        if (!starts(value)) {
            return false;
        }
        offset_ += value.size();
        return true;
    }

    /// Requires a structural token at the XML cursor.
    void require(std::string_view value) {
        if (!take(value)) {
            fail("unexpected XML token");
        }
    }

    /// Consumes XML whitespace and reports whether it separated two tokens.
    bool space() {
        const auto before = offset_;
        while (offset_ < input_.size() && xml_space(input_[offset_])) {
            ++offset_;
        }
        return before != offset_;
    }

    /// Reads the admitted initial and continuation characters of one XML name.
    std::string name() {
        if (offset_ == input_.size() || !name_start(input_[offset_])) {
            fail("expected ASCII XML vocabulary name");
        }
        const auto start = offset_++;
        while (offset_ < input_.size() && name_part(input_[offset_])) {
            ++offset_;
        }
        if (offset_ - start > 128) {
            fail("XML vocabulary name exceeds limit");
        }
        return std::string(input_.substr(start, offset_ - start));
    }

    /// Decodes a supported entity and checks the resulting scalar.
    std::uint32_t entity() {
        require("&");
        const auto end = input_.find(';', offset_);
        if (end == std::string_view::npos || end - offset_ > 16) {
            fail("invalid or excessive XML character reference");
        }
        auto token = input_.substr(offset_, end - offset_);
        offset_ = end + 1;
        if (token == "amp") {
            return '&';
        }
        if (token == "lt") {
            return '<';
        }
        if (token == "gt") {
            return '>';
        }
        if (token == "quot") {
            return '"';
        }
        if (token == "apos") {
            return '\'';
        }
        if (!token.starts_with('#')) {
            fail("named entities other than the five XML builtins are disabled");
        }
        token.remove_prefix(1);
        int radix = 10;
        if (token.starts_with('x')) {
            radix = 16;
            token.remove_prefix(1);
        }
        std::uint32_t codepoint = 0;
        const auto result = std::from_chars(token.data(), token.data() + token.size(), codepoint, radix);
        if (token.empty() || result.ec != std::errc{} || result.ptr != token.data() + token.size() ||
            !xml_character(codepoint)) {
            fail("invalid XML numeric character reference");
        }
        return codepoint;
    }

    /// Reads a quoted attribute, normalizes whitespace and expands admitted entities.
    std::string attribute_value() {
        if (offset_ == input_.size() || (input_[offset_] != '\'' && input_[offset_] != '"')) {
            fail("XML attribute must be quoted");
        }
        const auto delimiter = input_[offset_++];
        std::string result;
        while (offset_ < input_.size() && input_[offset_] != delimiter) {
            const auto current = input_[offset_];
            if (current == '<') {
                fail("literal less-than in XML attribute");
            }
            if (current == '&') {
                append_utf8(result, entity());
            } else if (xml_space(current)) {
                result += ' ';
                ++offset_;
                if (current == '\r' && starts("\n")) {
                    ++offset_;
                }
            } else {
                result += current;
                ++offset_;
            }
            if (result.size() > kMaximumAttributeBytes) {
                fail("XML attribute exceeds 4096 bytes");
            }
        }
        if (offset_ == input_.size()) {
            fail("unterminated XML attribute");
        }
        ++offset_;
        return result;
    }

    /// Collects unique attributes until the caller's tag terminator.
    Attributes attributes(std::string_view terminator) {
        Attributes result;
        while (true) {
            const bool separated = space();
            if (starts(terminator) || starts("/>")) {
                return result;
            }
            if (!separated || result.size() >= 8) {
                fail("missing attribute separator or excessive attributes");
            }
            auto key = name();
            space();
            require("=");
            space();
            auto value = attribute_value();
            if (!result.emplace(std::move(key), std::move(value)).second) {
                fail("duplicate XML attribute");
            }
        }
    }

    /// Checks the supported XML declaration fields before document parsing.
    void declaration() {
        require("<?xml");
        const auto values = attributes("?>");
        require("?>");
        const auto version = values.find("version");
        if (version == values.end() || version->second != "1.0") {
            fail("only XML version 1.0 is accepted");
        }
        for (const auto& [key, value] : values) {
            if (key == "version") {
                continue;
            }
            if (key == "encoding" && value == "UTF-8") {
                continue;
            }
            if (key == "standalone" && (value == "yes" || value == "no")) {
                continue;
            }
            fail("unsupported XML declaration field or encoding");
        }
    }

    /// Skips one XML comment after checking its delimiter rules.
    void comment() {
        require("<!--");
        const auto end = input_.find("-->", offset_);
        if (end == std::string_view::npos ||
            input_.substr(offset_, end - offset_).find("--") != std::string_view::npos ||
            (end > offset_ && input_[end - 1] == '-')) {
            fail("malformed XML comment");
        }
        offset_ = end + 3;
    }

    /// Consumes whitespace and comments allowed between document structures.
    void miscellaneous() {
        while (true) {
            space();
            if (!starts("<!--")) {
                return;
            }
            comment();
        }
    }

    /// Checks one admitted DTD declaration within the bounded grammar subset.
    void dtd_declaration(std::string_view prefix) {
        require(prefix);
        if (!space()) {
            fail("invalid internal DTD declaration");
        }
        const auto tag = name();
        if (!node_kind(tag) || !dtd_declarations_.emplace(std::string(prefix), tag).second) {
            fail("unknown or repeated internal DTD vocabulary declaration");
        }
        char quoted = 0;
        while (offset_ < input_.size()) {
            const auto current = input_[offset_];
            if (current == '&' || current == '%' || current == '<' || current == '[' || current == ']') {
                fail("DTD entity references and nested declarations are disabled");
            }
            if (quoted != 0) {
                ++offset_;
                if (current == quoted) {
                    quoted = 0;
                }
                continue;
            }
            if (current == '\'' || current == '"') {
                quoted = current;
                ++offset_;
            } else if (current == '>') {
                ++offset_;
                return;
            } else if (name_start(current)) {
                const auto token = name();
                if (token == "SYSTEM" || token == "PUBLIC" || token == "ENTITY") {
                    fail("external DTD references and entity declarations are disabled");
                }
            } else {
                ++offset_;
            }
        }
        fail("unterminated internal DTD declaration");
    }

    /// Reads the admitted doctype and processes its internal declarations.
    void doctype() {
        require("<!DOCTYPE");
        if (!space() || name() != "grammar") {
            fail("DOCTYPE must name grammar");
        }
        space();
        if (take(">")) {
            return;
        }
        if (!take("[")) {
            fail("external SYSTEM/PUBLIC DTD references are disabled");
        }
        while (true) {
            space();
            if (take("]")) {
                space();
                require(">");
                return;
            }
            if (starts("<!--")) {
                comment();
            } else if (starts("<!ELEMENT")) {
                dtd_declaration("<!ELEMENT");
            } else if (starts("<!ATTLIST")) {
                dtd_declaration("<!ATTLIST");
            } else {
                fail("only inert ELEMENT/ATTLIST declarations are accepted in the internal DTD");
            }
        }
    }

    /// Checks child element types against the grammar vocabulary.
    static bool child_allowed(std::string_view parent, std::string_view child) {
        if (parent.empty()) {
            return child == "grammar";
        }
        if (parent == "grammar") {
            return child == "BNFdef";
        }
        if (parent == "BNFdef") {
            return child == "rhs";
        }
        if (parent == "rhs") {
            return child == "alt" || child == "seeTheRules" || child == "opt" || child == "group" ||
                   child == "terminalsymbol" || child == "kw" || child == "sjkw" || child == "repeat" ||
                   child == "BNF";
        }
        if (parent == "alt") {
            return child == "allAltsFrom" || child == "bold" || child == "opt" || child == "group" ||
                   child == "terminalsymbol" || child == "kw" || child == "sjkw" || child == "repeat" ||
                   child == "BNF";
        }
        if (parent == "opt" || parent == "group") {
            return child == "alt" || child == "opt" || child == "group" || child == "terminalsymbol" ||
                   child == "kw" || child == "sjkw" || child == "repeat" || child == "BNF";
        }
        return false;
    }

    /// Identifies elements represented by attributes without nested grammar content.
    static bool empty_element(std::string_view tag) {
        return tag == "BNF" || tag == "allAltsFrom" || tag == "repeat" || tag == "seeTheRules";
    }

    /// Checks an attribute name against the vocabulary for its element type.
    static bool attribute_allowed(std::string_view tag, std::string_view attribute) {
        return (tag == "BNFdef" && (attribute == "name" || attribute == "predicative")) ||
               (tag == "BNF" && (attribute == "name" || attribute == "part" || attribute == "standard")) ||
               (tag == "allAltsFrom" && (attribute == "part" || attribute == "standard")) ||
               (tag == "terminalsymbol" && attribute == "unicode");
    }

    /// Fetches an attribute and reports its absence at the current cursor.
    std::string required_attribute(const Attributes& values, const std::string& key) const {
        const auto found = values.find(key);
        if (found == values.end() || found->second.empty()) {
            fail("missing or empty required XML attribute");
        }
        return found->second;
    }

    /// Returns an optional attribute value or an empty string.
    static std::string optional_attribute(const Attributes& values, const std::string& key) {
        const auto found = values.find(key);
        return found == values.end() ? std::string{} : found->second;
    }

    /// Records definitions and references under the current grammar rule owner.
    void inventory(std::string_view tag, const Attributes& values, std::string_view owner) {
        for (const auto& [key, value] : values) {
            if (!attribute_allowed(tag, key) || value.empty()) {
                fail("unknown or empty artifact attribute");
            }
        }
        if (tag == "BNFdef") {
            const auto component = required_attribute(values, "name");
            if (!inventory_.definitions.insert(component).second) {
                fail("duplicate BNF definition name");
            }
            const auto predicative = optional_attribute(values, "predicative");
            if (!predicative.empty() && predicative != "yes" && predicative != "no") {
                fail("predicative must be yes or no");
            }
            inventory_.predicative_definitions += predicative == "yes" ? 1 : 0;
        } else if (tag == "BNF") {
            Reference reference{required_attribute(values, "name"), optional_attribute(values, "part"),
                                optional_attribute(values, "standard")};
            ++inventory_.references[std::move(reference)];
            ++inventory_.reference_count;
        } else if (tag == "seeTheRules") {
            ++inventory_.semantic_rules[std::string(owner)];
            ++inventory_.semantic_rule_count;
        } else if (tag == "allAltsFrom") {
            Reference reference{std::string(owner), required_attribute(values, "part"),
                                optional_attribute(values, "standard")};
            ++inventory_.imported_alternatives[std::move(reference)];
            ++inventory_.imported_alternative_count;
        }
    }

    /// Accumulates text and entity data and emits the corresponding IR spans.
    void text(std::string_view tag, NodeKind kind, std::size_t parent) {
        const auto begin = offset_;
        const bool lexical = kind == NodeKind::terminal || kind == NodeKind::keyword ||
                             kind == NodeKind::json_keyword || kind == NodeKind::bold_text;
        std::string decoded;
        bool nonwhitespace = false;
        while (offset_ < input_.size() && input_[offset_] != '<') {
            if (starts("]]>")) {
                fail("CDATA close sequence is forbidden in character data");
            }
            if (input_[offset_] == '&') {
                const auto codepoint = entity();
                const bool whitespace =
                    codepoint == 9 || codepoint == 10 || codepoint == 13 || codepoint == 32;
                nonwhitespace = !whitespace || nonwhitespace;
                if (structure_) {
                    append_utf8(decoded, codepoint);
                }
            } else {
                const auto character = input_[offset_++];
                nonwhitespace = !xml_space(character) || nonwhitespace;
                if (structure_) {
                    decoded += character == '\r' ? '\n' : character;
                    if (character == '\r') {
                        static_cast<void>(take("\n"));
                    }
                }
            }
        }
        if (empty_element(tag) && offset_ != begin) {
            fail("EMPTY artifact element contains character data");
        }
        if ((tag == "grammar" || tag == "BNFdef" || tag == "rhs") && nonwhitespace) {
            fail("unexpected character data in structural artifact element");
        }
        if (structure_) {
            if (lexical) {
                (*structure_)[parent].text += decoded;
            } else if (nonwhitespace) {
                structure_->push_back(
                    {NodeKind::opaque_text, parent, begin, offset_, {}, std::move(decoded)});
            }
        }
    }

    /// Parses one nested grammar element and preserves its parent and source extent.
    void element(std::string_view parent, std::string_view owner, std::size_t depth, std::size_t parent_id) {
        if (depth >= kMaximumDepth || ++nodes_ > kMaximumNodes) {
            fail("XML node or nesting limit exceeded");
        }
        const auto begin = offset_;
        require("<");
        const auto tag = name();
        const auto kind = node_kind(tag);
        if (!kind || !child_allowed(parent, tag)) {
            fail("unknown or misplaced ISO grammar vocabulary element");
        }
        auto values = attributes(">");
        inventory(tag, values, owner);
        const auto ordinal = structure_ ? structure_->size() : 0;
        if (structure_) {
            structure_->push_back({*kind, parent_id, begin, 0, {}, {}});
        }
        if (tag == "BNFdef") {
            owner = values.at("name");
        }
        std::size_t children = 0;
        if (!take("/>")) {
            require(">");
            while (true) {
                if (take("</")) {
                    if (name() != tag) {
                        fail("mismatched XML closing element");
                    }
                    space();
                    require(">");
                    break;
                }
                if (starts("<!--")) {
                    comment();
                } else if (starts("<")) {
                    ++children;
                    element(tag, owner, depth + 1, ordinal);
                } else if (offset_ == input_.size()) {
                    fail("unterminated XML element");
                } else {
                    text(tag, *kind, ordinal);
                }
            }
        }
        if (tag == "BNFdef" && children != 1) {
            fail("BNFdef must contain exactly one rhs element");
        }
        if (structure_) {
            auto& node = (*structure_)[ordinal];
            node.end = offset_;
            node.attributes = std::move(values);
        }
    }

    std::string_view input_;
    std::size_t offset_ = 0;
    std::size_t nodes_ = 0;
    std::set<std::pair<std::string, std::string>> dtd_declarations_;
    Inventory inventory_;
    std::vector<Node>* structure_;
};

/// Escapes control bytes and delimiters for deterministic JSON strings.
std::string json_string(std::string_view value) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result = "\"";
    for (const auto character : value) {
        const auto byte = static_cast<unsigned char>(character);
        if (character == '"' || character == '\\') {
            result += '\\';
            result += character;
        } else if (byte < 0x20) {
            result += "\\u00";
            result += digits[byte >> 4];
            result += digits[byte & 0x0f];
        } else {
            result += character;
        }
    }
    result += '"';
    return result;
}

/// Classifies a grammar reference by its standard and part coordinates.
bool external(std::string_view part, std::string_view standard) {
    return (!part.empty() && part != "2") || (!standard.empty() && standard != "9075");
}

/// Borrows a recorded attribute for report and IR emission.
std::string_view attribute(const Attributes& values, const std::string& name) {
    const auto found = values.find(name);
    return found != values.end() ? std::string_view(found->second) : std::string_view{};
}

/// Writes the sorted per-name counts as a JSON object.
void name_counts(std::ostream& output, const std::map<std::string, std::size_t>& counts) {
    output << '[';
    bool first = true;
    for (const auto& [name, count] : counts) {
        output << (first ? "\n    " : ",\n    ") << "{\"name\": " << json_string(name)
               << ", \"occurrences\": " << count << '}';
        first = false;
    }
    output << (first ? "]" : "\n  ]");
}

/// Writes the ordered reference counts with their grammar coordinates.
void reference_counts(std::ostream& output, const std::map<Reference, std::size_t>& counts) {
    output << '[';
    bool first = true;
    for (const auto& [reference, count] : counts) {
        output << (first ? "\n    " : ",\n    ") << "{\"name\": " << json_string(reference.name)
               << ", \"part\": " << json_string(reference.part)
               << ", \"standard\": " << json_string(reference.standard) << ", \"occurrences\": " << count
               << '}';
        first = false;
    }
    output << (first ? "]" : "\n  ]");
}

/// Renders definition, reference and coverage counts for auditing.
std::string report(const Inventory& inventory) {
    std::size_t internal_count = 0;
    std::size_t external_count = 0;
    std::size_t missing_count = 0;
    std::set<std::string> internal_names;
    std::map<std::string, std::size_t> missing;
    std::map<Reference, std::size_t> external_references;
    for (const auto& [reference, occurrences] : inventory.references) {
        if (external(reference.part, reference.standard)) {
            external_count += occurrences;
            external_references.emplace(reference, occurrences);
        } else {
            internal_count += occurrences;
            internal_names.insert(reference.name);
            if (!inventory.definitions.contains(reference.name)) {
                missing[reference.name] += occurrences;
                missing_count += occurrences;
            }
        }
    }
    std::ostringstream output;
    output << "{\n  \"format_version\": 1,\n  \"audit_scope\": \"syntax_inventory_only\",\n"
              "  \"vocabulary_baseline\": \"ISO/IEC 9075-2:2023\",\n"
              "  \"source_authentication\": \"external_pinned_manifest_required\",\n"
              "  \"definitions_count\": "
           << inventory.definitions.size() << ",\n  \"references_count\": " << inventory.reference_count
           << ",\n  \"internal_references_count\": " << internal_count
           << ",\n  \"unique_internal_reference_names_count\": " << internal_names.size()
           << ",\n  \"external_references_count\": " << external_count
           << ",\n  \"missing_references_count\": " << missing_count
           << ",\n  \"semantic_rule_markers_count\": " << inventory.semantic_rule_count
           << ",\n  \"all_alternatives_markers_count\": " << inventory.imported_alternative_count
           << ",\n  \"predicative_definitions_count\": " << inventory.predicative_definitions
           << ",\n  \"parser_generation_ready\": false,\n"
              "  \"readiness_obligations\": [\"normative_semantics_not_encoded\", "
              "\"grammar_lowering_not_verified\"],\n"
              "  \"semantic_rule_productions\": ";
    name_counts(output, inventory.semantic_rules);
    output << ",\n  \"missing_reference_names\": ";
    name_counts(output, missing);
    output << ",\n  \"external_references\": ";
    reference_counts(output, external_references);
    output << ",\n  \"imported_alternative_productions\": ";
    reference_counts(output, inventory.imported_alternatives);
    output << "\n}\n";
    return output.str();
}

/// Emits one JSON Lines record per IR node with source and parent coordinates.
void write_ir(std::ostream& output, std::span<const Node> nodes, const Inventory& inventory,
              std::size_t source_bytes) {
    output.imbue(std::locale::classic());
    std::array<std::size_t, kVocabulary.size()> counts{};
    for (const auto& node : nodes) {
        ++counts[static_cast<std::size_t>(node.kind)];
    }
    output << "{\"record\":\"header\",\"format_version\":1,\"ir_scope\":\"ordered_bnf_structure\","
              "\"vocabulary_baseline\":\"ISO/IEC 9075-2:2023\","
              "\"source_authentication\":\"external_pinned_manifest_required\","
              "\"source_bytes\":"
           << source_bytes << ",\"nodes_count\":" << nodes.size()
           << ",\"parser_generation_ready\":false,"
              "\"readiness_obligations\":[\"normative_semantics_not_encoded\","
              "\"grammar_lowering_not_verified\",\"corrigendum_application_not_verified\"],\"kinds\":{";
    for (std::size_t key = 0; key < kVocabulary.size(); ++key) {
        output << (key == 0 ? "" : ",") << json_string(kVocabulary[key].second) << ':' << counts[key];
    }
    output << "}}\n";
    for (std::size_t ordinal = 0; ordinal < nodes.size(); ++ordinal) {
        const auto& node = nodes[ordinal];
        output << "{\"record\":\"node\",\"id\":" << ordinal
               << ",\"kind\":" << json_string(kVocabulary[static_cast<std::size_t>(node.kind)].second)
               << ",\"parent\":";
        if (ordinal == 0) {
            output << "null";
        } else {
            output << node.parent;
        }
        output << ",\"begin\":" << node.begin << ",\"end\":" << node.end;
        if (!node.attributes.empty()) {
            output << ",\"attributes\":{";
            bool first = true;
            for (const auto& [name, value] : node.attributes) {
                output << (first ? "" : ",") << json_string(name) << ':' << json_string(value);
                first = false;
            }
            output << '}';
        }
        if (node.kind == NodeKind::reference) {
            const auto part = attribute(node.attributes, "part");
            const auto standard = attribute(node.attributes, "standard");
            const auto resolution = external(part, standard)                                     ? "external"
                                    : inventory.definitions.contains(node.attributes.at("name")) ? "local"
                                                                                                 : "missing";
            output << ",\"resolution\":" << json_string(resolution);
        }
        if (!node.text.empty()) {
            output << ",\"text\":" << json_string(node.text);
        }
        output << "}\n";
    }
}

/// Reads a bounded grammar XML source before parsing.
std::string read_file(const char* path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("cannot open grammar input");
    }
    std::string source(kMaximumInputBytes + 1, '\0');
    input.read(source.data(), static_cast<std::streamsize>(source.size()));
    const auto bytes = static_cast<std::size_t>(input.gcount());
    if (input.bad() || (!input.eof() && input.fail())) {
        throw std::runtime_error("grammar input read failed");
    }
    if (bytes > kMaximumInputBytes) {
        throw std::runtime_error("XML input exceeds 1 MiB limit");
    }
    source.resize(bytes);
    return source;
}

/// Stops the auditor self-test on an unexpected outcome.
void check(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Wraps a test body in the supported grammar document structure.
std::string document(std::string_view body) {
    return "<grammar><BNFdef name=\"root\"><rhs>" + std::string(body) + "</rhs></BNFdef></grammar>";
}

/// Checks parsed IR structure, source spans and deterministic emission.
void ir_self_test() {
    const auto input = document("<alt><group><opt><kw>A</kw></opt><repeat/>"
                                "<terminalsymbol unicode=\"0026\">&amp;&#x3a9;\r\n &#13;</terminalsymbol>"
                                "<sjkw>key<!--layout-->value</sjkw><BNF name=\"root\"/>"
                                "<BNF name=\"remote\" part=\"14\"/><BNF name=\"absent\"/></group>"
                                "opaque &lt; <bold>constraint</bold><allAltsFrom part=\"16\"/></alt>"
                                "<seeTheRules/>");
    std::vector<Node> nodes;
    const auto inventory = Reader(input, &nodes).parse();
    using enum NodeKind;
    constexpr std::array expected = {
        std::pair{grammar, 0U},      std::pair{definition, 0U},
        std::pair{body, 1U},         std::pair{alternative, 2U},
        std::pair{group, 3U},        std::pair{optional, 4U},
        std::pair{keyword, 5U},      std::pair{repeat_marker, 4U},
        std::pair{terminal, 4U},     std::pair{json_keyword, 4U},
        std::pair{reference, 4U},    std::pair{reference, 4U},
        std::pair{reference, 4U},    std::pair{opaque_text, 3U},
        std::pair{bold_text, 3U},    std::pair{delegated_alternatives, 3U},
        std::pair{syntax_rules, 2U},
    };
    check(nodes.size() == expected.size(), "structural IR omitted or duplicated a fixture node");
    for (std::size_t ordinal = 0; ordinal < nodes.size(); ++ordinal) {
        const auto& node = nodes[ordinal];
        const auto [kind, parent] = expected[ordinal];
        check(node.kind == kind && node.parent == parent && node.begin < node.end,
              "structural IR nesting or node kind differs from the fixture");
        check(ordinal == 0 ? node.begin == 0 && node.end == input.size()
                           : node.parent < ordinal && nodes[node.parent].begin < node.begin &&
                                 node.end < nodes[node.parent].end && nodes[ordinal - 1].begin < node.begin,
              "structural IR source spans or ordering are invalid");
    }
    check(nodes[6].text == "A" && nodes[8].text == "&\xce\xa9\n \r" && nodes[9].text == "keyvalue" &&
              nodes[13].text == "opaque < " && nodes[14].text == "constraint" &&
              nodes[8].attributes.at("unicode") == "0026",
          "structural IR lost literal decodes or an opaque textual obligation");
    check(input.substr(nodes[7].begin, nodes[7].end - nodes[7].begin) == "<repeat/>" &&
              input.substr(nodes[13].begin, nodes[13].end - nodes[13].begin) == "opaque &lt; ",
          "structural IR did not retain the source range of an interpreted construct");
    std::ostringstream output;
    write_ir(output, nodes, inventory, input.size());
    const auto encoded = output.str();
    check(encoded.find("\"parent\":null,\"begin\":0") != std::string::npos &&
              encoded.find("\"unicode\":\"0026\"},\"text\":\"&\xce\xa9\\u000a \\u000d\"") !=
                  std::string::npos &&
              encoded.find("\"attributes\":{\"name\":\"root\"},\"resolution\":\"local\"") !=
                  std::string::npos &&
              encoded.find(
                  "\"attributes\":{\"name\":\"remote\",\"part\":\"14\"},\"resolution\":\"external\"") !=
                  std::string::npos &&
              encoded.find("\"attributes\":{\"name\":\"absent\"},\"resolution\":\"missing\"") !=
                  std::string::npos,
          "serialized IR lost provenance or a reference resolution");
    check(report(inventory) == report(Reader(input).parse()), "IR recording changed the structural audit");
}

/// Exercises XML acceptance, reference accounting and malformed document rejection.
void self_test() {
    ir_self_test();
    const auto input = document("<BNF name=\"root\"/><BNF name=\"absent\"/><BNF name=\"remote\" part=\"14\"/>"
                                "<seeTheRules/><alt><allAltsFrom part=\"16\"/></alt>");
    const auto inventory = Reader(input).parse();
    check(inventory.definitions.size() == 1 && inventory.reference_count == 3 &&
              inventory.semantic_rule_count == 1 && inventory.imported_alternative_count == 1,
          "artifact inventory regression");
    const auto output = report(inventory);
    check(output == report(Reader(input).parse()), "repeat report differs");
    check(output.find("\"missing_references_count\": 1") != std::string::npos &&
              output.find("\"external_references_count\": 1") != std::string::npos &&
              output.find("\"parser_generation_ready\": false") != std::string::npos,
          "unresolved obligations must remain machine visible");
    const std::string prefix = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
                               "<!DOCTYPE grammar [<!-- inert vocabulary -->"
                               "<!ELEMENT grammar (BNFdef*)><!ELEMENT BNFdef (rhs)>"
                               "<!ATTLIST BNFdef name CDATA #REQUIRED><!ELEMENT rhs ANY>]>";
    check(
        Reader(prefix +
               document(
                   "<terminalsymbol unicode=\"0026\">&amp;&lt;&gt;&quot;&apos;&#65;&#x3a9;</terminalsymbol>"))
                .parse()
                .definitions.size() == 1,
        "inert internal DTD and builtin/numeric character references");
    const auto escaped = Reader("<grammar><BNFdef name=\"root &amp; branch\"><rhs>"
                                "<BNF name=\"root &#38; branch\"/></rhs></BNFdef></grammar>")
                             .parse();
    check(report(escaped).find("\"missing_references_count\": 0") != std::string::npos,
          "attribute character references are resolved once");
    const std::string first = "<BNFdef name=\"a\"><rhs><BNF name=\"z\"/></rhs></BNFdef>";
    const std::string second = "<BNFdef name=\"z\"><rhs><BNF name=\"a\"/></rhs></BNFdef>";
    check(report(Reader("<grammar>" + first + second + "</grammar>").parse()) ==
              report(Reader("<grammar>" + second + first + "</grammar>").parse()),
          "inventory ordering depends on source definition order");
    std::vector<std::string> invalid = {
        "",
        "<grammar/>",
        "<grammar></grammar> trailing",
        "<grammar><BNFdef name=\"x\"/></grammar>",
        document("<unknown/>"),
        document("<BNF name=\"x\" extra=\"x\"/>"),
        document("<BNF name=\"x\" name=\"y\"/>"),
        document("<BNF/>"),
        document("<BNF name=\"x\"> </BNF>"),
        document("<seeTheRules><BNF name=\"x\"/></seeTheRules>"),
        document("<opt></group>"),
        document("<BNF name=\"&unknown;\"/>"),
        document("<BNF name=\"&#0;\"/>"),
        document("<BNF name=\"&#xD800;\"/>"),
        document("<BNF name=\"&#x110000;\"/>"),
        document("<kw><![CDATA[x]]></kw>"),
        document("&#x109;"),
        "<!DOCTYPE grammar SYSTEM \"file:///etc/passwd\"><grammar/>",
        "<!DOCTYPE grammar PUBLIC \"id\" \"https://invalid.example/x\"><grammar/>",
        "<!DOCTYPE grammar [<!ENTITY steal SYSTEM \"file:///etc/passwd\">]><grammar/>",
        "<!DOCTYPE grammar [<!ENTITY % remote SYSTEM \"https://invalid.example/x\">%remote;]><grammar/>",
        "<!DOCTYPE grammar [<!ELEMENT unknown EMPTY>]><grammar/>",
        "<!DOCTYPE grammar [<!ELEMENT grammar (BNFdef*)><!ELEMENT grammar ANY>]><grammar/>",
        "<?xml version=\"1.1\"?><grammar/>",
        "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><grammar/>",
        "<grammar><!-- invalid -- comment --></grammar>",
        "<grammar><?instruction test?></grammar>",
        "<grammar>" + first + first + "</grammar>",
        document(std::string("<kw>") + '\xc0' + '\xaf' + "</kw>"),
        std::string(kMaximumInputBytes + 1, ' ')};
    std::string deep;
    for (std::size_t index = 0; index < kMaximumDepth; ++index) {
        deep += "<group>";
    }
    for (std::size_t index = 0; index < kMaximumDepth; ++index) {
        deep += "</group>";
    }
    invalid.push_back(document(deep));
    std::string excessive;
    for (std::size_t index = 0; index < kMaximumNodes; ++index) {
        excessive += "<repeat/>";
    }
    invalid.push_back(document(excessive));
    for (const auto& malformed : invalid) {
        bool rejected = false;
        try {
            const auto parsed = Reader(malformed).parse();
            // An empty inventory is syntactically allowed but cannot be an auditable source grammar.
            rejected = parsed.definitions.empty();
        } catch (const std::exception&) {
            rejected = true;
        }
        check(rejected, "accepted malformed or unbounded artifact fixture");
    }
}

} // namespace

/// Runs self-tests or emits the inventory and optional structural IR.
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
            self_test();
            std::cout << "SQL grammar artifact audit regressions passed\n";
            return 0;
        }
        const bool ir = argc == 3 && std::string_view(argv[1]) == "--ir";
        if (argc != 2 && !ir) {
            std::cerr << "usage: glifistore_sql_grammar_audit [--ir] INPUT.xml | --self-test\n";
            return 2;
        }
        const auto source = read_file(argv[ir ? 2 : 1]);
        std::vector<Node> nodes;
        const auto inventory = Reader(source, ir ? &nodes : nullptr).parse();
        if (inventory.definitions.empty()) {
            throw std::runtime_error("artifact contains no BNF definitions");
        }
        if (ir) {
            write_ir(std::cout, nodes, inventory, source.size());
        } else {
            std::cout << report(inventory);
        }
        if (!std::cout.flush()) {
            throw std::runtime_error("grammar artifact output failed");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
