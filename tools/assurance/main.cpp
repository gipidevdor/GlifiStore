// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace {

struct Json {
    using Array = std::vector<Json>;
    using Object = std::map<std::string, Json>;
    std::variant<std::nullptr_t, bool, std::uint64_t, std::string, Array, Object> value;

    /// Looks up an object member and rejects a missing key.
    const Json& at(const std::string& key) const {
        return std::get<Object>(value).at(key);
    }

    /// Borrows the array when the parsed value has the expected type.
    const Array& array() const {
        return std::get<Array>(value);
    }

    /// Borrows the string when the parsed value has the expected type.
    const std::string& text() const {
        return std::get<std::string>(value);
    }

    /// Extracts a checked Boolean from the JSON value.
    bool boolean() const {
        return std::get<bool>(value);
    }
};

// The catalog deliberately uses a small JSON subset: unsigned integers and UTF-8
// strings, with ASCII escapes. Unsupported JSON forms fail rather than misparse.
class Parser {
  public:
    /// Borrows the bounded input for one JSON parse.
    explicit Parser(std::string_view input) : input_(input) {}

    /// Parses one JSON value and checks that only whitespace follows it.
    Json parse() {
        auto result = value(0);
        space();
        if (offset_ != input_.size()) {
            fail("trailing JSON input");
        }
        return result;
    }

  private:
    /// Reports a syntax error with the cursor's current byte offset.
    [[noreturn]] void fail(std::string_view message) const {
        throw std::runtime_error(std::string(message) + " at byte " + std::to_string(offset_));
    }

    /// Advances the cursor past JSON whitespace.
    void space() {
        while (offset_ < input_.size() && (input_[offset_] == ' ' || input_[offset_] == '\n' ||
                                           input_[offset_] == '\r' || input_[offset_] == '\t')) {
            ++offset_;
        }
    }

    /// Skips whitespace and consumes the requested delimiter when present.
    bool take(char expected) {
        space();
        if (offset_ < input_.size() && input_[offset_] == expected) {
            ++offset_;
            return true;
        }
        return false;
    }

    /// Requires the next nonspace token to match the structural delimiter.
    void require(char expected) {
        if (!take(expected)) {
            fail("unexpected JSON token");
        }
    }

    /// Decodes an escaped JSON string while rejecting malformed input.
    std::string string() {
        require('"');
        std::string result;
        while (offset_ < input_.size()) {
            const char current = input_[offset_++];
            if (current == '"') {
                return result;
            }
            if (static_cast<unsigned char>(current) < 0x20) {
                fail("control character in string");
            }
            if (current != '\\') {
                result.push_back(current);
                continue;
            }
            if (offset_ == input_.size()) {
                fail("incomplete string escape");
            }
            const char escaped = input_[offset_++];
            switch (escaped) {
            case '"':
            case '\\':
            case '/':
                result.push_back(escaped);
                break;
            case 'b':
                result.push_back('\b');
                break;
            case 'f':
                result.push_back('\f');
                break;
            case 'n':
                result.push_back('\n');
                break;
            case 'r':
                result.push_back('\r');
                break;
            case 't':
                result.push_back('\t');
                break;
            default:
                fail("unsupported string escape; write UTF-8 directly");
            }
        }
        fail("unterminated string");
    }

    /// Dispatches recursive values by their opening token and checks the nesting limit.
    Json value(std::size_t depth) {
        if (depth > 32) {
            fail("JSON nesting limit");
        }
        space();
        if (offset_ == input_.size()) {
            fail("missing value");
        }
        if (input_[offset_] == '"') {
            return Json{string()};
        }
        if (take('{')) {
            Json::Object object;
            if (!take('}')) {
                do {
                    auto key = string();
                    require(':');
                    if (!object.emplace(std::move(key), value(depth + 1)).second) {
                        fail("duplicate object key");
                    }
                } while (take(','));
                require('}');
            }
            return Json{std::move(object)};
        }
        if (take('[')) {
            Json::Array array;
            if (!take(']')) {
                do {
                    array.push_back(value(depth + 1));
                } while (take(','));
                require(']');
            }
            return Json{std::move(array)};
        }
        const auto remaining = input_.substr(offset_);
        if (remaining.starts_with("true")) {
            offset_ += 4;
            return Json{true};
        }
        if (remaining.starts_with("false")) {
            offset_ += 5;
            return Json{false};
        }
        if (remaining.starts_with("null")) {
            offset_ += 4;
            return Json{nullptr};
        }
        const auto begin = offset_;
        while (offset_ < input_.size() && input_[offset_] >= '0' && input_[offset_] <= '9') {
            ++offset_;
        }
        if (begin == offset_ || (offset_ - begin > 1 && input_[begin] == '0')) {
            fail("invalid unsigned integer");
        }
        std::uint64_t number = 0;
        const auto parsed = std::from_chars(input_.data() + begin, input_.data() + offset_, number);
        if (parsed.ec != std::errc{}) {
            fail("integer out of range");
        }
        return Json{number};
    }

    std::string_view input_;
    std::size_t offset_ = 0;
};

constexpr std::size_t kMaximumCatalogBytes = 1024 * 1024;

/// Reports an input that exceeds the assurance metadata size cap.
[[noreturn]] void reject_size(const std::filesystem::path& path) {
    throw std::runtime_error("catalog/evidence input exceeds 1 MiB: " + path.string());
}

/// Accumulates stream chunks under the byte limit before appending each chunk.
std::string read_bounded(std::istream& stream, const std::filesystem::path& path) {
    std::string result;
    std::array<char, 4096> buffer;
    for (;;) {
        const auto remaining = kMaximumCatalogBytes - result.size();
        const auto request = std::min(buffer.size(), remaining + 1);
        stream.read(buffer.data(), static_cast<std::streamsize>(request));
        if (stream.bad() || (stream.fail() && !stream.eof())) {
            throw std::runtime_error("read error: " + path.string());
        }
        const auto count = static_cast<std::size_t>(stream.gcount());
        if (count > remaining) {
            reject_size(path);
        }
        result.append(buffer.data(), count);
        if (stream.eof()) {
            return result;
        }
    }
}

/// Checks the file extent and delegates the bounded stream read.
std::string read_file(const std::filesystem::path& path) {
    if (std::filesystem::file_size(path) > kMaximumCatalogBytes) {
        reject_size(path);
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("cannot read " + path.string());
    }
    return read_bounded(stream, path);
}

/// Stops metadata verification with the supplied invariant diagnostic.
void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

/// Resolves an admitted repository-relative reference to an existing path.
void check_path(const std::filesystem::path& root, const std::string& reference) {
    const std::filesystem::path path(reference);
    require(!reference.empty() && !path.is_absolute(), "reference must be repository-relative: " + reference);
    for (const auto& part : path) {
        require(part != "..", "parent traversal in reference: " + reference);
    }
    require(std::filesystem::is_regular_file(root / path), "missing referenced file: " + reference);
}

using Records = std::map<std::string, const Json*>;

/// Indexes records by ID and rejects duplicates across the inventory.
Records records(const Json& project, const std::string& name, std::set<std::string>& all_ids) {
    Records result;
    for (const auto& record : project.at(name).array()) {
        const auto& id = record.at("id").text();
        require(!id.empty() && all_ids.insert(id).second, "empty or duplicate ID: " + id);
        result.emplace(id, &record);
    }
    return result;
}

/// Checks that every listed reference resolves in the expected inventory.
void check_references(const Json& record, const std::string& field, const Records& target) {
    for (const auto& reference : record.at(field).array()) {
        require(target.contains(reference.text()), "unknown " + field + " ID: " + reference.text());
    }
}

/// Checks each repository path referenced by the record field.
void check_paths(const std::filesystem::path& root, const Json& record, const std::string& field) {
    for (const auto& path : record.at(field).array()) {
        check_path(root, path.text());
    }
}

/// Validates traceability edges, evidence, requirement status and release gates.
void validate(const std::filesystem::path& root, const Json& project) {
    require(project.at("project").text() == "GlifiStore", "project must be GlifiStore");
    require(project.at("language").text() == "C++23", "implementation language must be C++23");
    require(!project.at("certified").boolean(), "prototype cannot claim certification");
    require(project.at("dal").text() == "unassigned", "DAL requires a separate approval plan");
    std::set<std::string> ids;
    const auto requirements = records(project, "requirements", ids);
    const auto evidence = records(project, "evidence", ids);
    const auto hazards = records(project, "hazards", ids);
    const auto gates = records(project, "gates", ids);
    require(!requirements.empty() && !hazards.empty() && !gates.empty(), "empty assurance catalog");
    for (const auto& [id, record] : evidence) {
        check_path(root, record->at("path").text());
        require(!record->at("platform").text().empty(), id + ": missing platform");
        require(!record->at("command").text().empty(), id + ": missing command");
        require(record->at("scope").text() == "local", id + ": only local evidence is currently qualified");
        const auto& result = record->at("result").text();
        require(result == "passed" || result == "failed", id + ": invalid evidence result");
    }
    for (const auto& [id, record] : requirements) {
        require(!record->at("authority").array().empty(), id + ": no normative authority");
        check_paths(root, *record, "authority");
        check_paths(root, *record, "implementation");
        check_paths(root, *record, "tests");
        check_references(*record, "evidence", evidence);
        const auto& status = record->at("status").text();
        require(status == "planned" || status == "implemented" || status == "locally_verified",
                id + ": invalid requirement status");
        if (status != "planned") {
            require(!record->at("implementation").array().empty(), id + ": no implementation");
        }
        if (status == "locally_verified") {
            require(!record->at("tests").array().empty(), id + ": no tests");
            require(!record->at("evidence").array().empty(), id + ": no evidence");
            for (const auto& reference : record->at("evidence").array()) {
                require(evidence.at(reference.text())->at("result").text() == "passed",
                        id + ": local verification references failed evidence");
            }
        }
        require(!record->at("residual_risk").text().empty(), id + ": missing residual risk");
    }
    for (const auto& [id, record] : hazards) {
        check_references(*record, "requirements", requirements);
        require(record->at("status").text() == "open", id + ": hazard acceptance not yet supported");
        require(!record->at("residual_risk").text().empty(), id + ": missing hazard residual risk");
    }
    for (const auto& [id, record] : gates) {
        check_references(*record, "requirements", requirements);
        check_references(*record, "evidence", evidence);
        require(record->at("status").text() == "open", id + ": release gate promotion is not implemented");
    }
}

/// Renders the checked project inventory into deterministic Markdown status.
std::string generated_status(const Json& project) {
    std::string result =
        "# Assurance status\n\nGenerated from `engineering/project.json` by the C++23 assurance tool.\n"
        "Metadata consistency is not proof of correctness or release acceptance.\n\n"
        "GlifiStore is an architectural prototype. Certification: none. DAL: unassigned.\n\n"
        "## Requirements\n\n| ID | Requirement | Status |\n| --- | --- | --- |\n";
    for (const auto& record : project.at("requirements").array()) {
        result += "| " + record.at("id").text() + " | " + record.at("title").text() + " | " +
                  record.at("status").text() + " |\n";
    }
    result += "\n## Gates\n\n| ID | Gate | Status |\n| --- | --- | --- |\n";
    for (const auto& record : project.at("gates").array()) {
        result += "| " + record.at("id").text() + " | " + record.at("title").text() + " | " +
                  record.at("status").text() + " |\n";
    }
    result += "\n## Open hazards\n\n";
    for (const auto& record : project.at("hazards").array()) {
        result += "- **" + record.at("id").text() + "** " + record.at("title").text() + ": " +
                  record.at("residual_risk").text() + "\n";
    }
    result += "\n## Evidence\n\n";
    const auto& evidence = project.at("evidence").array();
    if (evidence.empty()) {
        result += "No verification campaign has been recorded in this catalog.\n";
    }
    for (const auto& record : evidence) {
        result += "- **" + record.at("id").text() + "** " + record.at("result").text() + " on " +
                  record.at("platform").text() + "; [record](../" + record.at("path").text() + ").\n";
    }
    return result;
}

/// Exercises valid metadata and rejection of malformed or oversized input.
void self_test() {
    require(Parser("{\"a\":[true,false,null,42,\"x\"]}").parse().at("a").array().size() == 5,
            "valid JSON regression failed");
    for (const auto& malformed :
         {"{\"a\":1,\"a\":2}", "[1,]", "01", "{} garbage", "\"\\x\"", "18446744073709551616"}) {
        bool rejected = false;
        try {
            static_cast<void>(Parser(malformed).parse());
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, std::string("accepted malformed JSON: ") + malformed);
    }
    const std::string full_input(kMaximumCatalogBytes, 'x');
    std::istringstream exact(full_input);
    require(read_bounded(exact, "test") == full_input, "rejected exact byte limit");
    const std::string partial_input(4097, 'x');
    std::istringstream partial(partial_input);
    require(read_bounded(partial, "test") == partial_input, "lost partial final read");
    std::istringstream excess(full_input + 'x');
    std::istringstream bad;
    bad.setstate(std::ios::badbit);
    const auto rejects = [](std::istream& input, std::string_view message) {
        try {
            static_cast<void>(read_bounded(input, "test"));
        } catch (const std::runtime_error& failure) {
            return failure.what() == message;
        }
        return false;
    };
    require(rejects(excess, "catalog/evidence input exceeds 1 MiB: test"), "accepted excess input");
    require(rejects(bad, "read error: test"), "accepted failed input");
}

} // namespace

/// Checks the repository inventory and verifies or regenerates its status document.
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--self-test") {
            self_test();
            std::cout << "Assurance parser regressions passed\n";
            return 0;
        }
        if (argc < 2 || argc > 3 || (argc == 3 && std::string_view(argv[2]) != "--write-generated")) {
            std::cerr << "usage: glifistore_assurance REPOSITORY [--write-generated] | --self-test\n";
            return 2;
        }
        const auto root = std::filesystem::absolute(argv[1]);
        const auto input = read_file(root / "engineering/project.json");
        const auto project = Parser(input).parse();
        validate(root, project);
        const auto expected = generated_status(project);
        const auto output_path = root / "docs/status.md";
        if (argc == 3) {
            std::ofstream stream(output_path, std::ios::binary | std::ios::trunc);
            stream << expected;
            stream.close();
            require(static_cast<bool>(stream), "cannot write generated status");
        } else {
            require(read_file(output_path) == expected, "docs/status.md is stale; use --write-generated");
        }
        std::cout << "Assurance metadata valid; all release gates remain open\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "assurance: " << error.what() << '\n';
        return 1;
    }
}
