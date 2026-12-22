// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "glifistore/database.hpp"
#include "reference_measurement.hpp"
#include "storage/paged/column_segment.hpp"
#include "storage/paged/file.hpp"
#include "storage/paged/row_cursor.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace glifistore;
namespace paged = glifistore::storage::paged;
using Clock = std::chrono::steady_clock;
constexpr auto kWidth = std::size_t{8};
constexpr auto kBatch = std::size_t{256};
constexpr auto kAppend = std::uint64_t{32};
constexpr std::int64_t kOverlay = -9'999'999;

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void take(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool condition, std::string_view reason) {
    if (!condition) {
        throw std::runtime_error(std::string(reason));
    }
}

std::int64_t elapsed(Clock::time_point started) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
}

std::int64_t cell(std::uint64_t id, std::size_t column) {
    const auto value = static_cast<std::int64_t>(id + 17 * column);
    return column % 2 == 0 ? value : -value;
}

std::string insert_sql(std::size_t rows) {
    std::string sql = "INSERT INTO sample VALUES ";
    for (std::size_t row = 0; row < rows; ++row) {
        if (row) {
            sql += ',';
        }
        sql += "(?,?,?,?,?,?,?,?)";
    }
    return sql;
}

void seed(Transaction& transaction, std::uint64_t first, std::uint64_t count) {
    const auto full = insert_sql(kBatch);
    std::vector<Value> values;
    values.reserve(kBatch * kWidth);
    for (std::uint64_t offset = 0; offset < count;) {
        const auto batch = static_cast<std::size_t>(std::min<std::uint64_t>(kBatch, count - offset));
        values.clear();
        for (std::size_t row = 0; row < batch; ++row) {
            for (std::size_t column = 0; column < kWidth; ++column) {
                values.emplace_back(cell(first + offset + row, column));
            }
        }
        require(take(transaction.execute(batch == kBatch ? full : insert_sql(batch), values)).affected_rows ==
                    batch,
                "incremental fixture insert cardinality differs");
        offset += batch;
    }
}

struct Geometry {
    std::size_t old_groups{};
    std::size_t dirty_groups{};
    std::size_t clean_groups{};
    std::size_t clean_groups_reused{};
    std::size_t dirty_groups_reused{};
    std::uint64_t retained_versions{};
    bool retained_segment{};
    bool retained_index{};
    bool retained_logical_revision{};
};

/// Verify that the exact captured predecessor really has the intended physical overlays before timing.
void verify_predecessor(const std::filesystem::path& path, std::uint64_t rows,
                        const std::set<std::uint64_t>& updated) {
    const auto file = take(paged::File::open(path));
    const auto table = take(detail::read_paged_catalog_metadata(*file)).tables.front().table;
    require(table.consolidated_rows == rows - kAppend && table.row_id_high_water == rows,
            "captured predecessor extent differs");
    const auto epoch = take(file->pin_root_epoch());
    const paged::SegmentPageReader read = [&](paged::PageRef ref, paged::PageKind kind,
                                              std::span<std::byte> bytes) {
        return file->read_snapshot_page(*epoch, ref, kind, bytes);
    };
    auto directory = take(paged::RowDirectoryCursor::open(epoch, table, read));
    for (std::uint64_t id = 1; id <= rows; ++id) {
        const auto entry = take(directory.next());
        require(entry && entry->row_id == id &&
                    std::holds_alternative<paged::RowRecordLocation>(entry->location) ==
                        (id > rows - kAppend || updated.contains(id)),
                "captured predecessor's actual dirty groups differ");
    }
    require(!take(directory.next()), "captured predecessor contains extra identities");
}

Geometry verify_files(const std::filesystem::path& prior, const std::filesystem::path& current,
                      std::uint64_t rows, const std::set<std::uint64_t>& updated) {
    const auto predecessor = take(paged::File::open(prior));
    const auto successor = take(paged::File::open(current));
    const auto before = take(detail::read_paged_catalog_metadata(*predecessor)).tables.front().table;
    const auto after = take(detail::read_paged_catalog_metadata(*successor)).tables.front().table;
    require(before.consolidated_rows == rows - kAppend && after.consolidated_rows == rows &&
                before.row_id_high_water == rows && after.row_id_high_water == rows &&
                after.revision == before.revision + 1 && before.schema == after.schema,
            "incremental fixture descriptor differs");
    const auto old_epoch = take(predecessor->pin_root_epoch());
    const auto new_epoch = take(successor->pin_root_epoch());
    std::vector<paged::PageRef> old_blocks;
    std::vector<paged::PageRef> new_blocks;
    const auto reader = [](const paged::File& file, const paged::RootEpoch& epoch,
                           std::vector<paged::PageRef>& blocks) {
        return paged::SegmentPageReader{
            [&file, &epoch, &blocks](paged::PageRef ref, paged::PageKind kind, std::span<std::byte> bytes) {
                if (kind == paged::PageKind::column_block) {
                    blocks.push_back(ref);
                }
                return file.read_snapshot_page(epoch, ref, kind, bytes);
            }};
    };
    const auto old_read = reader(*predecessor, *old_epoch, old_blocks);
    const auto new_read = reader(*successor, *new_epoch, new_blocks);
    auto cursor = take(detail::PagedTableCursor::open(new_epoch, "sample", *successor));
    const auto& columns = cursor.schema().columns;
    auto old_segment = take(paged::ColumnSegmentReader::open(old_epoch->anchor(), before, columns, old_read));
    auto new_segment = take(paged::ColumnSegmentReader::open(new_epoch->anchor(), after, columns, new_read));
    auto old_directory = take(paged::RowDirectoryCursor::open(old_epoch, before, old_read));
    auto new_directory = take(paged::RowDirectoryCursor::open(new_epoch, after, new_read));
    Geometry result;
    result.retained_segment = old_segment.segment_id() == new_segment.segment_id();
    result.retained_index = before.primary_index == after.primary_index;
    result.retained_logical_revision = before.data_revision() == after.data_revision();
    const auto stride = paged::column_segment_group_rows();
    result.old_groups = static_cast<std::size_t>((before.consolidated_rows - 1) / stride + 1);
    std::set<std::uint64_t> dirty;
    for (const auto id : updated) {
        dirty.insert((id - 1) / stride);
    }
    for (std::uint64_t ordinal = rows - kAppend; ordinal < rows; ++ordinal) {
        dirty.insert(ordinal / stride);
    }
    result.dirty_groups = dirty.size();
    std::set<std::uint64_t> seen_groups;
    std::array<std::int64_t, kWidth> values;
    for (std::uint64_t id = 1; id <= rows; ++id) {
        const auto old_entry = take(old_directory.next());
        const auto new_entry = take(new_directory.next());
        require(old_entry && new_entry && old_entry->row_id == id && new_entry->row_id == id &&
                    new_entry->location ==
                        paged::RowLocation{paged::SegmentRowLocation{new_segment.segment_id(), id - 1}},
                "incremental durable locator differs");
        require(std::holds_alternative<paged::RowRecordLocation>(old_entry->location) ==
                    (id > rows - kAppend || updated.contains(id)),
                "the predecessor has exactly the declared row-record overlays and appended suffix");
        result.retained_versions += static_cast<std::uint64_t>(old_entry->version == new_entry->version);
        const auto group = (id - 1) / stride;
        if (std::holds_alternative<paged::SegmentRowLocation>(old_entry->location) &&
            seen_groups.insert(group).second) {
            old_blocks.clear();
            new_blocks.clear();
            const auto old_row = take(old_segment.row(*old_entry));
            const auto new_row = take(new_segment.row(*new_entry));
            require(old_row.values == new_row.values && !old_blocks.empty() && !new_blocks.empty(),
                    "retained group sample differs");
            if (dirty.contains(group)) {
                result.dirty_groups_reused += static_cast<std::size_t>(old_blocks == new_blocks);
            } else {
                ++result.clean_groups;
                result.clean_groups_reused += static_cast<std::size_t>(old_blocks == new_blocks);
            }
        }
        require(take(cursor.next_dense_bigints(values)) && cursor.last_row_id() == id,
                "reopened cursor row identity differs");
        for (std::size_t column = 0; column < values.size(); ++column) {
            const auto expected = column == 1 && updated.contains(id) ? kOverlay : cell(id, column);
            require(values[column] == expected, "reopened exact cell differs");
        }
    }
    require(!take(old_directory.next()) && !take(new_directory.next()) &&
                !take(cursor.next_dense_bigints(values)),
            "incremental durable cursor exceeds fixture extent");
    require(result.retained_index, "incremental placement retains exact key path");
    require(result.retained_logical_revision, "incremental placement retains logical revision");
    require(result.dirty_groups_reused == 0, "incremental placement replaces dirty group pages");
    const auto expected_clean =
        result.old_groups - static_cast<std::size_t>(std::ranges::count_if(
                                dirty, [&](auto group) { return group < result.old_groups; }));
    require(result.clean_groups == expected_clean, "clean-group witness population differs");
    return result;
}

void run(const std::filesystem::path& path, std::uint64_t rows, std::size_t updates) {
    const auto initial = rows - kAppend;
    const auto stride = paged::column_segment_group_rows();
    std::set<std::uint64_t> updated;
    for (std::size_t group = 0; group < updates; ++group) {
        updated.insert(group * stride + 1);
    }
    const auto prior = std::filesystem::path(path.string() + ".before");
    constexpr auto schema =
        "CREATE TABLE sample (id BIGINT PRIMARY KEY,v1 BIGINT NOT NULL,v2 BIGINT NOT NULL,"
        "v3 BIGINT NOT NULL,v4 BIGINT NOT NULL,v5 BIGINT NOT NULL,v6 BIGINT NOT NULL,"
        "v7 BIGINT NOT NULL) STORAGE HYBRID";
    {
        const auto db = take(Database::open(path, {.max_workers = 4, .enable_paged_consolidation = true}));
        take(db.execute(schema));
        auto transaction = take(db.begin_transaction());
        seed(transaction, 1, initial);
        take(transaction.commit());
        take(db.consolidate());
        auto overlay = take(db.begin_transaction());
        for (const auto id : updated) {
            const std::array<Value, 2> parameters{Value{kOverlay}, Value{static_cast<std::int64_t>(id)}};
            require(take(overlay.execute("UPDATE sample SET v1=? WHERE id=?", parameters)).affected_rows == 1,
                    "dirty-group overlay did not update one row");
        }
        take(overlay.commit());
        auto append = take(db.begin_transaction());
        seed(append, initial + 1, kAppend);
        take(append.commit());
        const auto before_bytes = std::filesystem::file_size(path);
        const auto wal = std::filesystem::path(path.string() + ".wal");
        require(std::filesystem::file_size(wal) == 0, "the dirty predecessor has an installed empty WAL");
        require(std::filesystem::copy_file(path, prior), "capture exact stable predecessor main image");
        require(std::filesystem::copy_file(wal, prior.string() + ".wal"),
                "capture the predecessor's bound empty WAL");
        verify_predecessor(prior, rows, updated);
        const auto before_metrics = take(bench::capture_metrics());
        const auto started = Clock::now();
        take(db.consolidate());
        const auto elapsed_ns = elapsed(started);
        const auto after_metrics = take(bench::capture_metrics());
        const auto after_bytes = std::filesystem::file_size(path);
        require(std::filesystem::file_size(wal) == 0, "incremental placement has an installed empty WAL");
        require(after_bytes >= before_bytes && (after_bytes - before_bytes) % paged::kPageBytes == 0,
                "incremental file extent differs");
        std::cout << "{\"rows\":" << rows << ",\"columns\":" << kWidth << ",\"updated_groups\":" << updates
                  << ",\"appended_rows\":" << kAppend << ",\"main_before_bytes\":" << before_bytes
                  << ",\"main_after_bytes\":" << after_bytes
                  << ",\"new_main_pages\":" << (after_bytes - before_bytes) / paged::kPageBytes
                  << ",\"setup_peak_rss_bytes\":" << before_metrics.memory.peak_bytes
                  << ",\"consolidate_ns\":" << elapsed_ns << ",\"process_metrics\":";
        take(bench::write_process_metrics(std::cout, before_metrics, after_metrics, elapsed_ns));
        require(take(db.query("SELECT COUNT(*) FROM sample")).rows.front().values.front() ==
                    Value{static_cast<std::int64_t>(rows)},
                "public count differs after incremental placement");
    }
    const auto geometry = verify_files(prior, path, rows, updated);
    std::cout << ",\"old_groups\":" << geometry.old_groups << ",\"dirty_groups\":" << geometry.dirty_groups
              << ",\"clean_groups\":" << geometry.clean_groups
              << ",\"clean_groups_reused\":" << geometry.clean_groups_reused
              << ",\"dirty_groups_reused\":" << geometry.dirty_groups_reused
              << ",\"retained_versions\":" << geometry.retained_versions
              << ",\"retained_segment\":" << (geometry.retained_segment ? "true" : "false")
              << ",\"retained_index\":true"
              << ",\"retained_logical_revision\":true,\"oracle\":\"all-cells-verified\"}\n";
}

std::uint64_t positive(std::string_view input) {
    std::uint64_t value = 0;
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() && value != 0,
            "invalid positive input");
    return value;
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: incremental-probe rows updated-groups path");
    const auto rows = positive(argv[1]);
    const auto updates = positive(argv[2]);
    require((rows == 10'000 || rows == 100'000 || rows == 1'000'000) && (updates == 1 || updates == 4),
            "unadmitted incremental fixture");
    run(argv[3], rows, static_cast<std::size_t>(updates));
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
