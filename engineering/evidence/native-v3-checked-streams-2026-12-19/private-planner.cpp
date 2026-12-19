// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "catalog/paged_primary_read.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;
namespace paged = glifistore::storage::paged;
using Clock = std::chrono::steady_clock;
constexpr std::size_t kWidth = 30;
constexpr std::size_t kKey = 7;
constexpr paged::Identity kDatabase{23, 71};

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <class T> T take(Result<T> result) {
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

std::int64_t elapsed(Clock::time_point started) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
}

std::int64_t cell(std::size_t ordinal, std::size_t column, std::size_t count) {
    if (column == kKey) {
        return static_cast<std::int64_t>(ordinal + 1);
    }
    return (static_cast<std::int64_t>(ordinal) - static_cast<std::int64_t>(count / 2)) * 31 +
           static_cast<std::int64_t>(column);
}

/// Bind the identical private owner through each revision's normal planning interface.
template <typename Write> void bind_private_owner(Write& source, const detail::PagedTableBuffer& owner) {
    if constexpr (requires { source.private_rows = &owner; }) {
        source.private_rows = &owner;
    } else {
        source.read = [&owner](std::size_t ordinal) { return owner.read(ordinal); };
    }
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 3, "usage: private-planner FILE ROWS");
    const std::string_view count_text{argv[2]};
    std::size_t count = 0;
    const auto parsed = std::from_chars(count_text.data(), count_text.data() + count_text.size(), count);
    require(parsed.ec == std::errc{} && parsed.ptr == count_text.data() + count_text.size() &&
                (count == 1000 || count == 100000 || count == 1000000),
            "unsupported fixture count");
    const std::filesystem::path path{argv[1]};
    require(!std::filesystem::exists(path), "database output must be new");
    std::vector<Column> columns;
    detail::PagedTableBuffer rows(kWidth);
    for (std::size_t column = 0; column < kWidth; ++column) {
        columns.push_back({"c" + std::to_string(column), SqlType::bigint, column == kKey, false});
    }
    Row row;
    row.values.resize(kWidth);
    auto started = Clock::now();
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        for (std::size_t column = 0; column < kWidth; ++column) {
            row.values[column] = cell(ordinal, column, count);
        }
        success(rows.append(ordinal + 1, row));
    }
    const auto staging_ns = elapsed(started);
    const auto staging_rss = take(platform::benchmark_resident_memory());
    auto file = take(paged::File::create(path, kDatabase));
    auto base = take(file->pin_root_epoch());
    detail::PagedTableWrite source{
        .name = "dense",
        .columns = columns,
        .primary_key_columns = {},
        .storage = StorageMode::row,
        .row_id_high_water = count,
        .consolidated_rows = 0,
        .row_count = count,
        .read = {},
        .read_key_ordinal = [](std::size_t ordinal) -> Result<std::size_t> { return ordinal; }};
    bind_private_owner(source, rows);
    started = Clock::now();
    const auto plan = take(detail::plan_paged_table_replacements(*file, *base, std::span{&source, 1}));
    const auto plan_ns = elapsed(started);
    const auto plan_rss = take(platform::benchmark_resident_memory());
    started = Clock::now();
    success(detail::publish_paged_catalog(*file, plan));
    const auto publish_ns = elapsed(started);
    const auto publish_rss = take(platform::benchmark_resident_memory());
    base.reset();
    file.reset();
    require(std::filesystem::file_size(path.string() + ".wal") == 0, "WAL was not retired");
    file = take(paged::File::open(path));
    require(take(file->anchor()) == plan.target(), "reopen differs from acknowledged target");
    auto epoch = take(file->pin_root_epoch());
    auto cursor = take(detail::PagedTableCursor::open(epoch, "dense", *file));
    std::array<std::int64_t, kWidth> decoded;
    for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
        require(take(cursor.next_dense_bigints(decoded)) && cursor.last_row_id() == ordinal + 1,
                "row geometry differs");
        for (std::size_t column = 0; column < kWidth; ++column) {
            require(decoded[column] == cell(ordinal, column, count), "exact cell oracle differs");
        }
    }
    require(!take(cursor.next_dense_bigints(decoded)), "unexpected trailing row");
    for (const auto ordinal : {std::size_t{0}, count / 2, count - 1}) {
        const auto found =
            take(detail::read_paged_primary_row(*file, "dense", Value{cell(ordinal, kKey, count)}));
        require(found && found->values.size() == kWidth, "missing key");
        for (std::size_t column = 0; column < kWidth; ++column) {
            require(found->values[column] == Value{cell(ordinal, column, count)}, "exact key oracle differs");
        }
    }
    std::cout << "{\"oracle\":\"all_cells_and_three_keys_exact\",\"rows\":" << count << ",\"cols\":" << kWidth
              << ",\"staging_ns\":" << staging_ns << ",\"plan_ns\":" << plan_ns
              << ",\"publish_ns\":" << publish_ns << ",\"staging_rss_bytes\":" << staging_rss.current_bytes
              << ",\"staging_peak_rss_bytes\":" << staging_rss.peak_bytes
              << ",\"plan_rss_bytes\":" << plan_rss.current_bytes
              << ",\"plan_peak_rss_bytes\":" << plan_rss.peak_bytes
              << ",\"publish_rss_bytes\":" << publish_rss.current_bytes
              << ",\"publish_peak_rss_bytes\":" << publish_rss.peak_bytes
              << ",\"page_count\":" << plan.page_count()
              << ",\"main_bytes\":" << std::filesystem::file_size(path) << "}\n";
    return std::cout ? EXIT_SUCCESS : EXIT_FAILURE;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
