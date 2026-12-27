#include "core/state.hpp"
#include "glifistore/database.hpp"
#include "glifistore/storage/snapshot_file.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace glifistore;
using namespace glifistore::detail;

constexpr std::size_t kRows = 48;
constexpr std::size_t kKeyBytes = 512 * 1024;
constexpr std::string_view kTableName = "keyed";

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

char fill_byte(std::size_t ordinal) {
    return static_cast<char>('m' + ordinal % 13);
}

std::string key(std::size_t ordinal) {
    std::string text(kKeyBytes, fill_byte(ordinal));
    text[0] = '\0';
    text[1] = static_cast<char>(ordinal);
    return text;
}

void setup(std::string_view shape, const std::filesystem::path& path) {
    CatalogState catalog;
    catalog.generation = 1;
    auto& table = catalog.tables[std::string(kTableName)];
    table.storage = StorageMode::hybrid;
    table.columns = {{"key", SqlType::text, true, false, 0}, {"flag", SqlType::boolean, false, false, 0}};
    const auto base_rows = shape == "mixed" ? kRows / 2 : 0;
    if (base_rows != 0) {
        auto base = std::make_shared<ColumnSegment>();
        base->row_count = base_rows;
        base->columns.resize(table.columns.size());
        for (std::size_t i = 0; i < base_rows; ++i) {
            base->columns[0].emplace_back(key(i));
            base->columns[1].emplace_back(i % 2 != 0);
        }
        table.base = std::move(base);
    }
    for (auto i = base_rows; i < kRows; ++i) {
        table.delta.push_back(Row{{key(i), i % 2 != 0}});
    }
    auto bytes = take(encode_catalog(catalog));
    auto store = take(storage::SnapshotFile::open(path));
    const auto committed = store->commit_owned(storage::Snapshot{1, std::move(bytes)});
    if (!committed) {
        throw std::runtime_error(committed.error().message);
    }
}

void measure(const std::filesystem::path& path) {
    const auto start = std::chrono::steady_clock::now();
    auto database = take(Database::open(path, DatabaseOptions{.max_workers = 1}));
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
    struct rusage usage{};
    require(getrusage(RUSAGE_SELF, &usage) == 0, "getrusage succeeds");
    // Observe the database-open peak before constructing an owning SQL result.
    const auto result = take(database.query("SELECT \"key\", flag FROM keyed"));
    require(result.columns == std::vector<std::string>{"key", "flag"} && result.rows.size() == kRows,
            "all reopened rows and columns are present");
    for (std::size_t i = 0; i < kRows; ++i) {
        const auto& row = result.rows[i];
        const auto& text = std::get<std::string>(row.values[0]);
        require(text.size() == kKeyBytes && text[0] == '\0' && text[1] == static_cast<char>(i) &&
                    std::ranges::all_of(std::string_view(text).substr(2),
                                        [i](char value) { return value == fill_byte(i); }) &&
                    std::get<bool>(row.values[1]) == (i % 2 != 0),
                "every reopened key byte, row order and BOOLEAN flag agree with "
                "the oracle");
    }
    std::cout << elapsed.count() << ',' << usage.ru_maxrss << '\n';
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string_view(argv[1]) == "measure") {
            measure(argv[2]);
        } else if (argc == 4 && std::string_view(argv[1]) == "setup" &&
                   (std::string_view(argv[2]) == "mixed" || std::string_view(argv[2]) == "delta")) {
            setup(argv[2], argv[3]);
        } else {
            throw std::runtime_error("usage: probe measure FILE | probe setup mixed|delta FILE");
        }
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
