#include "glifistore/database.hpp"
#include "glifistore/storage/snapshot_file.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

using glifistore::Database;
using glifistore::QueryResult;
using glifistore::Result;

template <class T>
T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void check(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool condition, std::string_view failure) {
    if (!condition) {
        throw std::runtime_error(std::string(failure));
    }
}

const std::string old_text = "long owning text, logical row 2 before the mutation";
const std::string new_text = "long owning text, logical row 2 after the mutation";

void check_text(const QueryResult& result, std::string_view expected) {
    require(result.rows.size() == 1 && result.rows.front().values.size() == 1 &&
                std::get<std::string>(result.rows.front().values.front()) == expected,
            "unexpected projected text");
}

void exercise(const std::filesystem::path& path, std::string_view label, std::size_t width, std::int64_t rows) {
    std::string create = "CREATE TABLE t (id BIGINT PRIMARY KEY";
    for (std::size_t column = 2; column < width; ++column) {
        create += ", c" + std::to_string(column) + " BIGINT";
    }
    create += ", note TEXT) STORAGE ROW";
    constexpr std::string_view project = "SELECT note FROM t WHERE id = 2";
    {
        auto database = take(Database::open(path, glifistore::DatabaseOptions{1}));
        static_cast<void>(take(database.execute(create)));
        auto writer = take(database.begin_transaction());
        for (std::int64_t row = 1; row <= rows; ++row) {
            const auto key = row == rows - 1 ? rows : row == rows ? rows - 1 : row;
            const auto& text = key == 2 ? old_text : new_text;
            const auto inserted = take(writer.execute("INSERT INTO t (id, note) VALUES (?, ?)", key, text));
            require(inserted.affected_rows == 1, "unexpected inserted row count");
        }
        check(writer.commit());

        auto reader = take(database.begin_transaction());
        auto edit = take(database.begin_transaction());
        const auto changed = take(edit.execute("UPDATE t SET note = ? WHERE id = 2", new_text));
        require(changed.affected_rows == 1, "unexpected updated row count");
        check(edit.commit());
        check_text(take(reader.query(project)), old_text);
        check_text(take(database.query(project)), new_text);
        check(reader.commit());
    }
    {
        auto reopened = take(Database::open(path, glifistore::DatabaseOptions{1}));
        check_text(take(reopened.query(project)), new_text);
        const auto aggregate = take(reopened.query("SELECT COUNT(*), SUM(id) FROM t"));
        const auto& values = aggregate.rows.front().values;
        require(std::get<std::int64_t>(values[0]) == rows &&
                    std::get<std::int64_t>(values[1]) == rows * (rows + 1) / 2,
                "unexpected reopened aggregate");
    }
    {
        auto file = take(glifistore::storage::SnapshotFile::open(path));
        const auto snapshot = take(file->read());
        std::uint64_t hash = 14695981039346656037ULL;
        for (const auto byte : snapshot.payload) {
            hash = (hash ^ std::to_integer<std::uint8_t>(byte)) * 1099511628211ULL;
        }
        const auto output = path.parent_path() / (std::string(label) + "." + std::to_string(width) + ".payload");
        std::ofstream bytes(output, std::ios::binary);
        bytes.write(reinterpret_cast<const char*>(snapshot.payload.data()),
                    static_cast<std::streamsize>(snapshot.payload.size()));
        require(static_cast<bool>(bytes), "cannot save checked payload");
        std::cout << width << " " << rows << " " << snapshot.payload.size() << " " << hash << "\n";
    }
    require(std::filesystem::remove(path), "cannot remove test database");
    static_cast<void>(std::filesystem::remove(path.string() + ".wal"));
}

int main(int argc, char** argv) try {
    require(argc == 3, "expected scratch directory and version label");
    const auto path = std::filesystem::path(argv[1]) / "wide-smoke.gsdb";
    exercise(path, argv[2], 9, 70);
    exercise(path, argv[2], 512, 70);
    exercise(path, argv[2], 513, 70);
    exercise(path, argv[2], 10000, 5);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << "\n";
    return 1;
}
