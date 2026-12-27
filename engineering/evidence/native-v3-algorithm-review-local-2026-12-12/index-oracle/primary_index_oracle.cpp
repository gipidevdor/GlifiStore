// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "core/state.hpp"
#include "storage/paged/row_values.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;
namespace paged = glifistore::storage::paged;

constexpr std::size_t kWidth = 30;
constexpr std::size_t kDenseRows = 1'423;
constexpr std::size_t kSparseRows = 2 * paged::kMaxRowDirectoryLeafEntries + 5;

template <typename T> T take(Result<T> value) {
    if (!value) {
        throw std::runtime_error(value.error().message);
    }
    return std::move(*value);
}

void success(Result<void> value) {
    if (!value) {
        throw std::runtime_error(value.error().message);
    }
}

detail::Table dense(bool inverted) {
    detail::Table table;
    table.storage = StorageMode::row;
    std::vector<Column> columns;
    columns.reserve(kWidth);
    columns.push_back({"id", SqlType::bigint, true, false});
    for (std::size_t column = 1; column < kWidth; ++column) {
        columns.push_back({"c" + std::to_string(column), SqlType::bigint, false, false});
    }
    table.columns = std::move(columns);
    table.delta = detail::DeltaRows{detail::DeltaRows::Format::bigints};
    for (std::size_t row = 0; row < kDenseRows; ++row) {
        const auto cells = table.delta.append_bigints_row(kWidth);
        const auto rank = inverted && row < 2 ? 1 - row : row;
        const auto key = rank == 0                ? std::numeric_limits<std::int64_t>::min()
                         : rank == kDenseRows - 1 ? std::numeric_limits<std::int64_t>::max()
                                                  : static_cast<std::int64_t>(rank) - 700;
        cells.front() = key;
        for (std::size_t column = 1; column < kWidth; ++column) {
            cells[column] = static_cast<std::int64_t>(row * 31 + column) - 20'000;
        }
        success(table.row_ids.append_recovered(2 * row + 1));
    }
    success(table.row_ids.finish_recovery(2 * kDenseRows + 3));
    const auto erased = detail::DeltaRows::kRowsPerBlock - 1;
    success(table.row_ids.erase_one(erased));
    if (!table.delta.erase_one(erased)) {
        throw std::runtime_error("packed source could not remove its row");
    }
    return table;
}

detail::Table fragmented() {
    detail::Table table;
    table.storage = StorageMode::row;
    table.columns =
        std::vector<Column>{{"ordinal", SqlType::bigint, false, false}, {"payload", SqlType::text}};
    for (std::size_t ordinal = 0; ordinal < kSparseRows; ++ordinal) {
        const auto length = ordinal == 225   ? paged::kInlineTextBytes + 1
                            : ordinal == 469 ? std::size_t{25'000}
                                             : std::size_t{33};
        auto text = std::string(length, ordinal % 2 == 0 ? 'a' : 'b');
        text[1] = '\0';
        Row row{{static_cast<std::int64_t>(ordinal), std::move(text)}};
        table.delta.push_back(std::move(row));
        success(table.row_ids.append_recovered(2 * ordinal + 1));
    }
    success(table.row_ids.finish_recovery(2 * kSparseRows + 10));
    return table;
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) {
        return EXIT_FAILURE;
    }
    const auto args = std::span{argv, static_cast<std::size_t>(argc)};
    detail::CatalogState catalog;
    catalog.tables.emplace("dense", dense(false));
    catalog.tables.emplace("inverted", dense(true));
    catalog.tables.emplace("fragmented", fragmented());
    detail::Table empty;
    empty.storage = StorageMode::row;
    empty.columns = std::vector<Column>{{"ordinal", SqlType::bigint}};
    catalog.tables.emplace("zero", std::move(empty));

    const auto file = take(paged::File::create(std::filesystem::path{args[1]}, {23, 71}));
    const auto plan = take(detail::plan_catalog_additions(*file, catalog));
    success(detail::publish_paged_catalog(*file, plan));
    const auto inspected = take(detail::read_paged_catalog(*file));
    if (inspected.live_rows != 2 * (kDenseRows - 1) + kSparseRows || inspected.tables != 4 ||
        inspected.primary_keys != 2 * (kDenseRows - 1)) {
        throw std::runtime_error("ordered primary index oracle did not recover its entire input");
    }
    std::cout << "generation " << plan.target().generation << " pages " << plan.page_count() << " live rows "
              << inspected.live_rows << " unary keys " << inspected.primary_keys << '\n';
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
