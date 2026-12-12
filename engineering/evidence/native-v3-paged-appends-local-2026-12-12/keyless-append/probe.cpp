// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::Database;
using glifistore::DatabaseOptions;
using glifistore::Result;
using glifistore::Value;
using Clock = std::chrono::steady_clock;

constexpr auto kWidth = std::size_t{8};
constexpr auto kBatch = std::size_t{512};
constexpr std::string_view kSchema =
    "CREATE TABLE sample (c0 BIGINT NOT NULL, c1 BIGINT NOT NULL, c2 BIGINT NOT NULL, "
    "c3 BIGINT NOT NULL, c4 BIGINT NOT NULL, c5 BIGINT NOT NULL, c6 BIGINT NOT NULL, "
    "c7 BIGINT NOT NULL) STORAGE ROW";
constexpr std::string_view kSingle = "INSERT INTO sample VALUES (?,?,?,?,?,?,?,?)";
constexpr std::string_view kVerify = "SELECT * FROM sample WHERE c0 >= ? AND c0 < ?";
constexpr DatabaseOptions kOptions{.max_workers = 1};

void require(bool valid, std::string_view message) {
    if (!valid) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

constexpr std::int64_t cell(std::size_t row, std::size_t column) noexcept {
    if (column == 0) {
        return static_cast<std::int64_t>(row);
    }
    return static_cast<std::int64_t>((row * (column * 17 + 3) + column * 127) % 1'000'003) - 500'001;
}

std::array<Value, kWidth> row_values(std::size_t row) {
    std::array<Value, kWidth> values;
    for (std::size_t column = 0; column < kWidth; ++column) {
        values[column] = cell(row, column);
    }
    return values;
}

std::string insert_sql(std::size_t rows) {
    std::string sql(kSingle);
    for (std::size_t row = 1; row < rows; ++row) {
        sql += ",(?,?,?,?,?,?,?,?)";
    }
    return sql;
}

void seed(const std::filesystem::path& path, std::size_t count) {
    require(!std::filesystem::exists(path), "fixture path must be fresh");
    auto database = take(Database::open(path, kOptions));
    static_cast<void>(take(database.execute(kSchema)));
    auto writer = take(database.begin_transaction());
    const auto full = insert_sql(kBatch);
    std::vector<Value> values;
    values.reserve(kBatch * kWidth);
    for (std::size_t first = 0; first < count;) {
        const auto batch = std::min(kBatch, count - first);
        values.clear();
        for (std::size_t row = first; row < first + batch; ++row) {
            for (std::size_t column = 0; column < kWidth; ++column) {
                values.emplace_back(cell(row, column));
            }
        }
        const auto partial = batch == kBatch ? std::string{} : insert_sql(batch);
        const auto sql = partial.empty() ? std::string_view(full) : std::string_view(partial);
        auto result = take(writer.execute(sql, std::span<const Value>{values}));
        require(result.affected_rows == batch && result.rows.empty(), "incorrect fixture batch result");
        first += batch;
    }
    success(writer.commit());
    std::cout << "{\"seed_rows\":" << count << "}\n";
}

void append(const std::filesystem::path& path, std::size_t rows) {
    const auto first_row = row_values(rows);
    const auto next_row = row_values(rows + 1);
    require(std::filesystem::exists(path), "seed fixture is missing");
    const auto open_start = Clock::now();
    auto database = take(Database::open(path, kOptions));
    const auto open_ns = elapsed(open_start);

    const auto first_start = Clock::now();
    auto first = take(database.execute(kSingle, std::span<const Value>{first_row}));
    const auto first_ns = elapsed(first_start);
    require(first.affected_rows == 1 && first.rows.empty(), "incorrect first append result");

    const auto second_start = Clock::now();
    auto second = take(database.execute(kSingle, std::span<const Value>{next_row}));
    const auto second_ns = elapsed(second_start);
    require(second.affected_rows == 1 && second.rows.empty(), "incorrect warm append result");

    std::cout << "{\"open_ns\":" << open_ns << ",\"first_ns\":" << first_ns << ",\"second_ns\":" << second_ns
              << ",\"acknowledged_rows\":[" << first.affected_rows << ',' << second.affected_rows << "]}\n";
}

void verify(const std::filesystem::path& path, std::size_t expected) {
    require(std::filesystem::exists(path), "verification fixture is missing");
    const auto database = take(Database::open(path, kOptions));
    const auto summary = take(database.query("SELECT COUNT(*) FROM sample"));
    require(summary.rows.size() == 1 &&
                summary.rows.front().values == std::vector<Value>{static_cast<std::int64_t>(expected)},
            "row count differs after reopening");

    constexpr auto kDigestBasis = std::uint64_t{14'695'981'039'346'656'037ULL};
    constexpr auto kDigestFactor = std::uint64_t{1'099'511'628'211ULL};
    auto digest = kDigestBasis;
    const auto add = [&](std::int64_t input) {
        for (auto bits = static_cast<std::uint64_t>(input), byte = std::uint64_t{0}; byte < 8; ++byte) {
            // The unsigned multiplication is the specified modular FNV-1a fold.
            digest = (digest ^ (bits & 255U)) * kDigestFactor;
            bits >>= 8U;
        }
    };
    constexpr auto kVerificationWindow = std::size_t{40'000};
    for (std::size_t first = 0; first < expected;) {
        const auto stop = std::min(expected, first + kVerificationWindow);
        const std::array<Value, 2> bounds{static_cast<std::int64_t>(first), static_cast<std::int64_t>(stop)};
        auto pages = take(database.query_pages(kVerify, bounds));
        require(pages.columns().size() == kWidth, "verification column count differs");
        for (std::size_t column = 0; column < kWidth; ++column) {
            require(pages.columns()[column] == "c" + std::to_string(column), "column label differs");
        }
        auto seen = first;
        while (const auto page = take(pages.next())) {
            for (const auto& row : *page) {
                require(seen < stop && row.values.size() == kWidth, "verification row extent differs");
                for (std::size_t column = 0; column < kWidth; ++column) {
                    const auto* value = std::get_if<std::int64_t>(&row.values[column]);
                    require(value && *value == cell(seen, column),
                            "typed cell or row encounter order differs");
                    add(*value);
                }
                ++seen;
            }
        }
        require(seen == stop, "verification window omitted a row");
        first = stop;
    }
    std::cout << "{\"rows\":" << expected << ",\"columns\":" << kWidth << ",\"fnv1a64\":\"" << std::hex
              << digest << "\"}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: keyless-insert {seed|append|verify} path rows");
    const std::filesystem::path path(argv[2]);
    const std::string_view digits(argv[3]);
    std::size_t rows = 0;
    const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), rows);
    require(parsed.ec == std::errc{} && parsed.ptr == digits.data() + digits.size() && rows > 0 &&
                rows <= 100'002,
            "invalid diagnostic row extent");
    const std::string_view mode(argv[1]);
    if (mode == "seed") {
        seed(path, rows);
    } else if (mode == "append") {
        append(path, rows);
    } else if (mode == "verify") {
        verify(path, rows);
    } else {
        require(false, "unknown diagnostic mode");
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
