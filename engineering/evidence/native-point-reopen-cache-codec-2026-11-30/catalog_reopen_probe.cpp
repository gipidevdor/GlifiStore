#include "glifistore/database.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {

constexpr std::int64_t kBaseRows = 50000;
constexpr std::int64_t kRows = 60000;
constexpr std::int64_t kBatchRows = 1024;
constexpr std::size_t kMaximumSamples = 15;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void take(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

void seed_segment(glifistore::Database& database, std::int64_t first, std::int64_t end, bool disorder) {
    auto transaction = take(database.begin_transaction());
    for (auto offset = first; offset < end;) {
        std::string sql = "INSERT INTO measured VALUES ";
        auto index = offset;
        for (; index < end && index - offset < kBatchRows; ++index) {
            const auto source = disorder && index >= kRows - 2 ? kRows - 1 - (index - (kRows - 2)) : index;
            if (index != offset) {
                sql += ',';
            }
            sql += '(';
            sql += std::to_string(source - kRows / 2);
            sql += ',';
            sql += std::to_string(source % 97);
            sql += ')';
        }
        require(take(transaction.execute(sql)).affected_rows == static_cast<std::size_t>(index - offset),
                "seed INSERT count differs");
        offset = index;
    }
    take(transaction.commit());
}

void seed(const std::filesystem::path& path, std::string_view order) {
    require(order == "ordered" || order == "late-disorder", "invalid fixture key order");
    auto wal = path;
    wal += ".wal";
    require(!std::filesystem::exists(path) && !std::filesystem::exists(wal),
            "fixture database or WAL already exists");
    auto database = take(glifistore::Database::open(path, {.max_workers = 1}));
    static_cast<void>(take(database.execute(
        "CREATE TABLE measured (id BIGINT PRIMARY KEY, amount BIGINT NOT NULL) STORAGE HYBRID")));
    seed_segment(database, 0, kBaseRows, false);
    take(database.consolidate());
    seed_segment(database, kBaseRows, kRows, order == "late-disorder");
}

void verify(const std::filesystem::path& path) {
    auto database = take(glifistore::Database::open(path, {.max_workers = 1}));
    const auto result = take(database.query("SELECT id, amount FROM measured ORDER BY id"));
    require(result.rows.size() == static_cast<std::size_t>(kRows), "reopened row count differs");
    for (std::int64_t row = 0; row < kRows; ++row) {
        const auto& values = result.rows[static_cast<std::size_t>(row)];
        require(take(values.get<std::int64_t>(0)).get() == row - kRows / 2 &&
                    take(values.get<std::int64_t>(1)).get() == row % 97,
                "reopened scalar differs");
    }
    std::cout << "verified " << kRows << " ordered result rows\n";
}

void measure(const std::filesystem::path& path, std::string_view count) {
    std::size_t samples = 0;
    const auto parsed = std::from_chars(count.data(), count.data() + count.size(), samples);
    require(parsed.ec == std::errc{} && parsed.ptr == count.data() + count.size() && samples != 0 &&
                samples <= kMaximumSamples,
            "sample count must be in 1..15");
    using Clock = std::chrono::steady_clock;
    using Nanoseconds = std::chrono::nanoseconds;
    std::array<Nanoseconds::rep, kMaximumSamples> elapsed{};
    for (std::size_t index = 0; index < samples; ++index) {
        const auto begin = Clock::now();
        auto database = take(glifistore::Database::open(path, {.max_workers = 1}));
        elapsed[index] = std::chrono::duration_cast<Nanoseconds>(Clock::now() - begin).count();
    }
    std::cout << "iteration,reopen_ns\n";
    for (std::size_t index = 0; index < samples; ++index) {
        std::cout << index + 1 << ',' << elapsed[index] << '\n';
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc >= 3 && argc <= 4, "usage: probe seed FILE ORDER | verify FILE | measure FILE SAMPLES");
        const std::filesystem::path path(argv[2]);
        const std::string_view mode(argv[1]);
        if (mode == "seed" && argc == 4) {
            seed(path, argv[3]);
        } else {
            require(std::filesystem::is_regular_file(path), "fixture file is absent");
            if (mode == "verify" && argc == 3) {
                verify(path);
            } else if (mode == "measure" && argc == 4) {
                measure(path, argv[3]);
            } else {
                throw std::runtime_error("invalid probe arguments");
            }
        }
        require(std::cout.good(), "cannot write probe output");
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
