// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <iostream>
#include <limits>
#include <optional>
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
constexpr std::string_view kUsage = "usage: glifistore [database.gsdb]\n"
                                    "One SQL statement per input line.\n"
                                    ".begin, .commit, .rollback, .consolidate, .help, .quit\n";

enum class Command { sql, begin, commit, rollback, consolidate, help };

/// Classifies recognized dot commands and defaults to SQL.
Command command_for(std::string_view line) {
    if (line == ".begin") {
        return Command::begin;
    }
    if (line == ".commit") {
        return Command::commit;
    }
    if (line == ".rollback") {
        return Command::rollback;
    }
    if (line == ".consolidate") {
        return Command::consolidate;
    }
    if (line == ".help") {
        return Command::help;
    }
    return Command::sql;
}

/// Reads one bounded line, drains oversized input and normalizes a terminal carriage return.
[[nodiscard]] Result<std::optional<std::string_view>> read_line(std::string& buffer) {
    auto& input = std::cin;
    input.getline(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    if (input.bad() || std::ferror(stdin)) {
        return std::unexpected(Error{ErrorCode::io, "could not read standard input"});
    }
    const auto count = static_cast<std::size_t>(input.gcount());
    if (input.eof() && count == 0) {
        return std::nullopt;
    }
    if (input.fail()) {
        input.clear();
        input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        if (input.bad() || std::ferror(stdin)) {
            return std::unexpected(Error{ErrorCode::io, "could not read standard input"});
        }
        return std::unexpected(Error{ErrorCode::limit, "input line exceeds 1 MiB limit"});
    }
    // getline counts the delimiter when it finds one; the delimiter is not stored.
    std::string_view line(buffer.data(), input.eof() ? count : count - 1);
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    if (line.size() > kMaxLineBytes) {
        return std::unexpected(Error{ErrorCode::limit, "input line exceeds 1 MiB limit"});
    }
    return line;
}

/// Formats each scalar by type, using enough digits to round-trip DOUBLE.
void print(const glifistore::Value& value) {
    std::visit(
        [](const auto& item) {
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
            } else {
                std::cout << item;
            }
        },
        value);
}

/// Prints the checked diagnostic with optional source offset and indeterminate outcome context.
void report(const Error& error, bool include_offset = false) {
    if (error.code == ErrorCode::indeterminate) {
        std::cerr << "Indeterminate outcome. Close and reopen the database. ";
    }
    std::cerr << error.message;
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
                                    std::optional<Transaction>& transaction) {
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
            print(row.values[index]);
        }
        std::cout << '\n';
    }
    return {};
}

/// Runs the bounded line loop and rolls back an unfinished transaction on exit.
int run_session(const Database& database) {
    std::string buffer(kMaxLineBytes + 2, '\0');
    std::optional<Transaction> transaction;
    bool failed = false;
    while (true) {
        const auto input = read_line(buffer);
        if (!input) {
            report(input.error());
            failed = true;
            if (input.error().code == ErrorCode::io) {
                break;
            }
            continue;
        }
        if (!*input || **input == ".quit") {
            break;
        }
        const auto line = **input;
        if (line.empty()) {
            continue;
        }
        const auto command = command_for(line);
        const auto result = dispatch(command, line, database, transaction);
        if (!result) {
            report(result.error(), command == Command::sql);
            failed = true;
        }
        if (!std::cout) {
            break;
        }
    }
    if (transaction) {
        transaction.reset();
        std::cerr << "active transaction rolled back when the session ended\n";
        failed = true;
    }
    if (const auto flushed = flush_output(); !flushed) {
        report(flushed.error());
        failed = true;
    }
    return failed ? 1 : 0;
}

} // namespace

/// Opens the requested database, runs the CLI session and maps failures to exit status.
int main(int argc, char** argv) {
    if (argc > 2) {
        std::cerr << kUsage;
        return 2;
    }
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--help") {
            std::cout << kUsage;
            if (const auto flushed = flush_output(); !flushed) {
                report(flushed.error());
                return 1;
            }
            return 0;
        }
        const auto database = Database::open(argc == 2 ? argv[1] : ":memory:");
        if (!database) {
            report(database.error());
            return 1;
        }
        return run_session(*database);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
