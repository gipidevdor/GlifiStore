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

enum class Command { sql, begin, commit, rollback, consolidate, help, quit };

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
[[nodiscard]] Command command_for(std::string_view line) noexcept {
    if (line.starts_with('.')) {
        for (const auto& descriptor : kDotCommands) {
            if (line == descriptor.name) {
                return descriptor.command;
            }
        }
    }
    return Command::sql;
}

/// Read short lines in place and continue a full first segment in the reusable long buffer.
[[nodiscard]] Result<std::optional<std::string_view>> read_line(std::span<char> short_buffer,
                                                                std::unique_ptr<char[]>& long_buffer) {
    auto& input = std::cin;
    auto buffer = long_buffer ? std::span{long_buffer.get(), kLongBufferBytes} : short_buffer;
    std::size_t prefix = 0;
    while (true) {
        input.getline(buffer.data() + prefix, static_cast<std::streamsize>(buffer.size() - prefix));
        if (input.bad() || std::ferror(stdin)) {
            return std::unexpected(Error{ErrorCode::io, "could not read standard input"});
        }
        const auto count = static_cast<std::size_t>(input.gcount());
        if (input.eof() && count == 0 && prefix == 0) {
            return std::nullopt;
        }
        if (input.fail() && !input.eof()) {
            input.clear();
            if (!long_buffer) {
                // The short read filled its payload without consuming a delimiter.
                long_buffer = std::make_unique_for_overwrite<char[]>(kLongBufferBytes);
                std::copy_n(buffer.data(), count, long_buffer.get());
                buffer = std::span{long_buffer.get(), kLongBufferBytes};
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
        std::string_view line(buffer.data(), prefix + (input.eof() ? count : count - 1));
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
    std::size_t run_start = 0;
    for (std::size_t offset = 0; offset < text.size();) {
        const auto first = static_cast<unsigned char>(text[offset]);
        const auto width = utf8_width(text.substr(offset));
        const bool c1 = width == 2 && first == 0xc2 && static_cast<unsigned char>(text[offset + 1]) <= 0x9f;
        if (width != 0 && first >= 0x20 && first != 0x7f && !c1) {
            offset += width;
            continue;
        }
        output << text.substr(run_start, offset - run_start);
        const auto escaped_width = std::max(width, std::size_t{1});
        for (const auto raw : text.substr(offset, escaped_width)) {
            const auto byte = static_cast<unsigned char>(raw);
            const std::array<char, 4> escaped{'\\', 'x', hex[byte >> 4U], hex[byte & 0x0fU]};
            output.write(escaped.data(), static_cast<std::streamsize>(escaped.size()));
        }
        offset += escaped_width;
        run_start = offset;
    }
    output << text.substr(run_start);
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

/// Flushes buffered result output and converts stream failures into I/O errors.
[[nodiscard]] Result<void> flush_output() {
    if (!std::cout.flush() || std::ferror(stdout)) {
        return std::unexpected(Error{ErrorCode::io, "could not write standard output"});
    }
    return {};
}

/// Routes a session command or SQL statement through the current transaction owner.
[[nodiscard]] Result<void> dispatch(Command command, std::string_view line, const Database& database,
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
        return {};
    }
    case Command::commit: {
        if (!transaction) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "no active transaction to commit"});
        }
        auto result = transaction->commit();
        transaction.reset();
        return result;
    }
    case Command::rollback:
        if (!transaction) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "no active transaction to roll back"});
        }
        transaction.reset();
        return {};
    case Command::consolidate:
        if (transaction) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "cannot consolidate during a transaction"});
        }
        return database.consolidate();
    case Command::help:
        std::cout << kUsage;
        return {};
    case Command::quit:
        std::unreachable(); // run_session handles termination before dispatch.
    case Command::sql:
        break;
    }
    auto result = transaction ? transaction->execute(line) : database.execute(line);
    if (!result) {
        return std::unexpected(std::move(result.error()));
    }
    for (const auto& row : *result) {
        for (std::size_t index = 0; index < row.values.size(); ++index) {
            if (index != 0) {
                std::cout << '\t';
            }
            print(row.values[index], terminal_output);
        }
        std::cout << '\n';
    }
    return {};
}

/// Runs the bounded line loop and rolls back an unfinished transaction on exit.
int run_session(const Database& database, bool terminal_output, bool terminal_errors) {
    std::array<char, kShortBufferBytes> short_buffer;
    std::unique_ptr<char[]> long_buffer;
    std::optional<Transaction> transaction;
    bool failed = false;
    while (true) {
        const auto input = read_line(short_buffer, long_buffer);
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
        if (command == Command::quit) {
            break;
        }
        const auto result = dispatch(command, line, database, transaction, terminal_output);
        if (!result) {
            report(result.error(), terminal_errors, command == Command::sql);
            failed = true;
        }
        // A buffered output failure must become visible before dispatching the next command.
        if (!std::cout.flush() || std::ferror(stdout)) {
            break;
        }
    }
    if (transaction) {
        transaction.reset();
        std::cerr << "active transaction rolled back when the session ended\n";
        failed = true;
    }
    if (const auto flushed = flush_output(); !flushed) {
        report(flushed.error(), terminal_errors);
        failed = true;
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
            if (const auto flushed = flush_output(); !flushed) {
                report(flushed.error(), terminal_errors);
                return 1;
            }
            return 0;
        }
        const auto database = Database::open(argc == 2 ? argv[1] : ":memory:");
        if (!database) {
            report(database.error(), terminal_errors);
            return 1;
        }
        return run_session(*database, glifistore::platform::cli_stdout_is_terminal(), terminal_errors);
    } catch (const std::exception& error) {
        write_text(std::cerr, error.what(), terminal_errors);
        std::cerr << '\n';
        return 1;
    }
}
