// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "glifistore/database.hpp"
#include "storage/paged/file.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace glifistore;
namespace paged = glifistore::storage::paged;

constexpr std::int64_t kPrefix = 179;
constexpr std::int64_t kTotal = 735;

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

void insert(const Database& db, std::int64_t begin, std::int64_t end) {
    std::string sql = "INSERT INTO ledger VALUES ";
    std::vector<Value> values;
    for (auto row = begin; row < end; ++row) {
        sql += row == begin ? "(?, ?)" : ", (?, ?)";
        values.emplace_back(row);
        values.emplace_back(-row);
    }
    if (take(db.execute(sql, std::span<const Value>(values))).affected_rows !=
        static_cast<std::uint64_t>(end - begin)) {
        throw std::runtime_error("mixed fixture did not insert the admitted rows");
    }
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) {
        return EXIT_FAILURE;
    }
    const auto args = std::span{argv, static_cast<std::size_t>(argc)};
    const std::filesystem::path path{args[1]};
    {
        const auto initial = take(paged::File::create(path, {23, 71}));
        if (take(initial->anchor()).generation != 0) {
            throw std::runtime_error("mixed fixture did not start at an empty anchor");
        }
    }
    {
        const auto db = take(Database::open(path));
        take(db.execute("CREATE TABLE ledger (a BIGINT NOT NULL, b BIGINT NOT NULL) STORAGE HYBRID"));
        insert(db, 0, kPrefix);
        success(db.consolidate());
        insert(db, kPrefix, kTotal);
    }
    {
        const auto file = take(paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        const auto stats = take(detail::read_paged_catalog(*file));
        if (metadata.tables.size() != 1 ||
            metadata.tables.front().table.consolidated_rows != static_cast<std::uint64_t>(kPrefix) ||
            stats.live_rows != static_cast<std::uint64_t>(kTotal)) {
            throw std::runtime_error("mixed fixture did not retain the checked prefix and delta");
        }
        std::cout << "mixed " << stats.live_rows << " rows, prefix "
                  << metadata.tables.front().table.consolidated_rows << '\n';
    }
    const auto db = take(Database::open(path));
    const auto actual = take(db.query("SELECT a,b FROM ledger ORDER BY a")).rows;
    if (actual.size() != static_cast<std::size_t>(kTotal)) {
        throw std::runtime_error("mixed result size differs from the original rows");
    }
    for (std::size_t i = 0; i < actual.size(); ++i) {
        const auto ordinal = static_cast<std::int64_t>(i);
        if (actual[i].values != std::vector<Value>{ordinal, -ordinal}) {
            throw std::runtime_error("mixed result cell differs from the original row");
        }
    }
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
