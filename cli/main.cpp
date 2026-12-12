// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/cli_signals.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>

namespace {

using glifistore::Database;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::Transaction;

constexpr std::size_t kMaxLineBytes = 1024 * 1024;
constexpr std::size_t kShortBufferBytes = 4096;
constexpr std::size_t kLongBufferBytes = kMaxLineBytes + 2;
constexpr std::string_view kUsageHeading = "usage: glifistore [database.gsdb]\n"
                                           "One SQL statement per input line.\n";
constexpr std::string_view kCommandSeparator = ", ";
constexpr std::string_view kOutputError = "could not write standard output\n";

enum class Command { sql, begin, commit, rollback, consolidate, help, quit };
enum class SessionAction { resume, close };

struct DotCommand {
    std::string_view name;
    Command command;
};

constexpr std::array kDotCommands{
    DotCommand{".begin", Command::begin},       DotCommand{".commit", Command::commit},
    DotCommand{".rollback", Command::rollback}, DotCommand{".consolidate", Command::consolidate},
    DotCommand{".help", Command::help},         DotCommand{".quit", Command::quit},
};

// Keep help in one stream insertion by rendering the descriptor list at compile time.
constexpr auto kUsageBytes = [] {
    constexpr auto size = [] {
        std::size_t bytes = kUsageHeading.size() + (kDotCommands.size() - 1) * kCommandSeparator.size() + 1;
        for (const auto& descriptor : kDotCommands) {
            bytes += descriptor.name.size();
        }
        return bytes;
    }();
    std::array<char, size> bytes{};
    auto output = std::ranges::copy(kUsageHeading, bytes.begin()).out;
    std::string_view separator;
    for (const auto& descriptor : kDotCommands) {
        output = std::ranges::copy(separator, output).out;
        output = std::ranges::copy(descriptor.name, output).out;
        separator = kCommandSeparator;
    }
    *output = '\n';
    return bytes;
}();
constexpr std::string_view kUsage{kUsageBytes.data(), kUsageBytes.size()};

/// Match a complete dot command and pass ordinary lines directly to SQL.
[[nodiscard]] constexpr Command command_for(std::string_view line) noexcept {
    if (line.starts_with('.')) {
        for (const auto& descriptor : kDotCommands) {
            if (line == descriptor.name) {
                return descriptor.command;
            }
        }
    }
    return Command::sql;
}

/// Verify that the usage sequence round-trips through the complete-name classifier.
consteval bool dot_command_laws() {
    auto advertised = kUsage.substr(kUsageHeading.size());
    for (std::size_t index = 0; index < kDotCommands.size(); ++index) {
        const auto& descriptor = kDotCommands[index];
        if (!descriptor.name.starts_with('.') || descriptor.command == Command::sql ||
            command_for(descriptor.name) != descriptor.command || !advertised.starts_with(descriptor.name)) {
            return false;
        }
        for (const auto& earlier : std::span{kDotCommands}.first(index)) {
            if (earlier.name == descriptor.name || earlier.command == descriptor.command) {
                return false;
            }
        }
        advertised.remove_prefix(descriptor.name.size());
        if (index + 1 < kDotCommands.size()) {
            if (!advertised.starts_with(kCommandSeparator)) {
                return false;
            }
            advertised.remove_prefix(kCommandSeparator.size());
        }
    }
    return kUsage.starts_with(kUsageHeading) && advertised == "\n" && command_for("") == Command::sql &&
           command_for(".begin ") == Command::sql;
}

static_assert(dot_command_laws());

/// Own both input buffers behind the same borrowed-line lifetime.
class LineReader {
  public:
    /// Borrow the next line until the reader is modified or destroyed.
    [[nodiscard]] Result<std::optional<std::string_view>> read() &;

  private:
    // getline initializes the portion of the short buffer that read() returns.
    std::array<char, kShortBufferBytes> short_buffer_;
    std::unique_ptr<char[]> long_buffer_;
};

/// Read short lines in place and continue a full first segment in the reusable long buffer.
Result<std::optional<std::string_view>> LineReader::read() & {
    auto& input = std::cin;
    auto buffer =
        long_buffer_ ? std::span{long_buffer_.get(), kLongBufferBytes} : std::span<char>{short_buffer_};
    std::size_t prefix = 0;
    while (true) {
        const auto writable = buffer.subspan(prefix);
        input.getline(writable.data(), static_cast<std::streamsize>(writable.size()));
        if (input.bad() || std::ferror(stdin)) {
            return std::unexpected(Error{ErrorCode::io, "could not read standard input"});
        }
        const auto count = static_cast<std::size_t>(input.gcount());
        if (input.eof() && count == 0 && prefix == 0) {
            return std::nullopt;
        }
        if (input.fail() && !input.eof()) {
            input.clear();
            if (!long_buffer_) {
                // The short read filled its payload without consuming a delimiter.
                long_buffer_ = std::make_unique_for_overwrite<char[]>(kLongBufferBytes);
                std::ranges::copy(buffer.first(count), long_buffer_.get());
                buffer = std::span{long_buffer_.get(), kLongBufferBytes};
                prefix = count;
                continue;
            }
            input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            if (input.bad() || std::ferror(stdin)) {
                return std::unexpected(Error{ErrorCode::io, "could not read standard input"});
            }
            break;
        }
        // getline counts a consumed delimiter without storing it.
        const auto payload = buffer.first(prefix + (input.eof() ? count : count - 1));
        std::string_view line{payload.data(), payload.size()};
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        if (line.size() <= kMaxLineBytes) {
            return line;
        }
        break;
    }
    return std::unexpected(Error{ErrorCode::limit, "input line exceeds 1 MiB limit"});
}

/// Recognize a single scalar in a nonempty terminal byte span.
[[nodiscard]] std::size_t utf8_width(std::string_view text) noexcept {
    const auto first = static_cast<unsigned char>(text.front());
    if (first < 0x80) {
        return 1;
    }
    std::size_t width;
    if (first >= 0xc2 && first <= 0xdf) {
        width = 2;
    } else if (first >= 0xe0 && first <= 0xef) {
        width = 3;
    } else if (first >= 0xf0 && first <= 0xf4) {
        width = 4;
    } else {
        return 0;
    }
    if (text.size() < width) {
        return 0;
    }
    const auto second = static_cast<unsigned char>(text[1]);
    if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second > 0x9f) ||
        (first == 0xf0 && second < 0x90) || (first == 0xf4 && second > 0x8f)) {
        return 0;
    }
    const auto continuation = [](unsigned char byte) { return byte >= 0x80 && byte <= 0xbf; };
    return std::ranges::all_of(text.substr(1, width - 1), continuation) ? width : 0;
}

/// Keep dynamic row cells and diagnostics from acting as terminal controls.
void write_text(std::ostream& output, std::string_view text, bool terminal) {
    if (!terminal) {
        output << text;
        return;
    }
    constexpr std::string_view hex = "0123456789ABCDEF";
    std::array<char, 1024> buffer;
    std::size_t buffered = 0;
    const auto flush = [&] {
        if (buffered != 0) {
            output.write(buffer.data(), static_cast<std::streamsize>(buffered));
            buffered = 0;
        }
    };
    const auto append = [&](std::string_view piece) {
        if (piece.size() >= buffer.size()) {
            flush();
            output << piece;
            return;
        }
        if (piece.size() > buffer.size() - buffered) {
            flush();
        }
        std::ranges::copy(piece, buffer.begin() + static_cast<std::ptrdiff_t>(buffered));
        buffered += piece.size();
    };
    std::size_t run_start = 0;
    for (std::size_t offset = 0; offset < text.size();) {
        const auto first = static_cast<unsigned char>(text[offset]);
        const auto width = utf8_width(text.substr(offset));
        const bool c1 = width == 2 && first == 0xc2 && static_cast<unsigned char>(text[offset + 1]) <= 0x9f;
        if (width != 0 && first >= 0x20 && first != 0x7f && !c1) {
            offset += width;
            continue;
        }
        append(text.substr(run_start, offset - run_start));
        const auto escaped_width = std::max(width, std::size_t{1});
        for (const auto raw : text.substr(offset, escaped_width)) {
            const auto byte = static_cast<unsigned char>(raw);
            const std::array<char, 4> escaped{'\\', 'x', hex[byte >> 4U], hex[byte & 0x0fU]};
            append({escaped.data(), escaped.size()});
        }
        offset += escaped_width;
        run_start = offset;
    }
    if (run_start == 0) {
        output << text;
        return;
    }
    append(text.substr(run_start));
    flush();
}

/// Formats each scalar by type, using enough digits to round-trip DOUBLE.
void print(const glifistore::Value& value, bool terminal) {
    std::visit(
        [terminal](const auto& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::is_same_v<T, std::monostate>) {
                std::cout << "NULL";
            } else if constexpr (std::is_same_v<T, bool>) {
                std::cout << (item ? "TRUE" : "FALSE");
            } else if constexpr (std::is_same_v<T, double>) {
                // Room for the round-trip digits, signs, radix point and exponent of a DOUBLE.
                std::array<char, std::numeric_limits<double>::max_digits10 + 16> text;
                const auto [end, error] =
                    std::to_chars(text.data(), text.data() + text.size(), item, std::chars_format::general);
                if (error != std::errc{}) {
                    throw std::runtime_error("could not format DOUBLE output");
                }
                std::cout.write(text.data(), end - text.data());
            } else if constexpr (std::is_same_v<T, glifistore::Timestamp>) {
                auto text = item.to_string();
                text[10] = ' ';
                text.pop_back();
                std::cout << text;
            } else if constexpr (glifistore::detail::TypedScalar<T>) {
                std::cout << item.to_string();
            } else if constexpr (std::is_same_v<T, std::string>) {
                write_text(std::cout, item, terminal);
            } else {
                std::cout << item;
            }
        },
        value);
}

/// Prints the checked diagnostic and uses static text when the engine omits a message.
void report(const Error& error, bool terminal, bool include_offset = false) {
    std::string_view message = error.message;
    if (error.code == ErrorCode::indeterminate) {
        constexpr std::string_view recovery = "Indeterminate outcome. Close and reopen the database.";
        if (message.empty()) {
            message = recovery;
        } else {
            std::cerr << recovery << ' ';
        }
    } else if (message.empty()) {
        message = error.code == ErrorCode::limit ? "resource limit reached" : "operation failed";
    }
    write_text(std::cerr, message, terminal);
    if (include_offset) {
        std::cerr << " at " << error.offset;
    }
    std::cerr << '\n';
}

/// Flushes buffered output and checks both the C++ stream and native file state.
[[nodiscard]] bool flush_output() {
    return std::cout.flush() && std::ferror(stdout) == 0;
}

/// Routes a session command or SQL statement through the current transaction owner.
[[nodiscard]] Result<SessionAction> dispatch(Command command, std::string_view line, const Database& database,
                                             std::optional<Transaction>& transaction, bool terminal_output) {
    switch (command) {
    case Command::begin: {
        if (transaction) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "a transaction is already active"});
        }
        auto started = database.begin_transaction();
        if (!started) {
            return std::unexpected(std::move(started.error()));
        }
        transaction.emplace(std::move(*started));
        return SessionAction::resume;
    }
    case Command::commit: {
        if (!transaction) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "no active transaction to commit"});
        }
        auto result = transaction->commit();
        transaction.reset();
        if (!result) {
            return std::unexpected(std::move(result.error()));
        }
        return SessionAction::resume;
    }
    case Command::rollback:
        if (!transaction) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "no active transaction to roll back"});
        }
        transaction.reset();
        return SessionAction::resume;
    case Command::consolidate:
        if (transaction) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "cannot consolidate during a transaction"});
        }
        if (auto result = database.consolidate(); !result) {
            return std::unexpected(std::move(result.error()));
        }
        return SessionAction::resume;
    case Command::help:
        std::cout << kUsage;
        return SessionAction::resume;
    case Command::quit:
        return SessionAction::close;
    case Command::sql:
        break;
    }
    auto result = transaction ? transaction->execute_pages(line) : database.execute_pages(line);
    if (!result) {
        return std::unexpected(std::move(result.error()));
    }
    for (;;) {
        auto page = result->next();
        if (!page) {
            return std::unexpected(std::move(page.error()));
        }
        if (!*page) {
            break;
        }
        for (const auto& row : **page) {
            for (std::size_t index = 0; index < row.values.size(); ++index) {
                if (index != 0) {
                    std::cout << '\t';
                }
                print(row.values[index], terminal_output);
            }
            std::cout << '\n';
        }
    }
    return SessionAction::resume;
}

/// Runs the bounded line loop and rolls back an unfinished transaction on exit.
int run_session(const Database& database, bool terminal_output, bool terminal_errors) {
    LineReader reader;
    std::optional<Transaction> transaction;
    bool failed = false;
    bool output_failed = false;
    while (true) {
        const auto input = reader.read();
        if (!input) {
            report(input.error(), terminal_errors);
            failed = true;
            if (input.error().code == ErrorCode::io) {
                break;
            }
            continue;
        }
        if (!*input) {
            break;
        }
        const auto line = **input;
        if (line.empty()) {
            continue;
        }
        const auto command = command_for(line);
        const auto result = dispatch(command, line, database, transaction, terminal_output);
        if (!result) {
            report(result.error(), terminal_errors, command == Command::sql);
            failed = true;
        } else if (*result == SessionAction::close) {
            break;
        }
        // A buffered output failure must become visible before dispatching the next command.
        if (!flush_output()) {
            output_failed = true;
            break;
        }
    }
    if (transaction) {
        transaction.reset();
        std::cerr << "active transaction rolled back when the session ended\n";
        failed = true;
    }
    if (output_failed || !flush_output()) {
        std::cerr << kOutputError;
        return 1;
    }
    return failed ? 1 : 0;
}

} // namespace

/// Opens the requested database, runs the CLI session and maps failures to exit status.
int main(int argc, char** argv) {
    if (!glifistore::platform::configure_cli_pipe_errors()) {
        std::cerr << "could not configure standard-output error handling\n";
        return 1;
    }
    if (argc > 2) {
        std::cerr << kUsage;
        return 2;
    }
    const bool terminal_errors = glifistore::platform::cli_stderr_is_terminal();
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--help") {
            std::cout << kUsage;
            if (!flush_output()) {
                std::cerr << kOutputError;
                return 1;
            }
            return 0;
        }
        const auto database = Database::open(argc == 2 ? argv[1] : ":memory:");
        if (!database) {
            report(database.error(), terminal_errors);
            return 1;
        }
        // The session has no read prompt and flushes before dispatching another line.
        std::cin.tie(nullptr);
        return run_session(*database, glifistore::platform::cli_stdout_is_terminal(), terminal_errors);
    } catch (const std::exception& error) {
        write_text(std::cerr, error.what(), terminal_errors);
        std::cerr << '\n';
        return 1;
    }
}
