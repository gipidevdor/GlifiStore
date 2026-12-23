// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "glifistore/database.hpp"
#include "storage/paged/file.hpp"
#include "vfs/fault_hook.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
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
namespace fault = glifistore::vfs::detail::testing;

void require(bool condition, std::string_view diagnostic) {
    if (!condition) {
        throw std::runtime_error(std::string(diagnostic));
    }
}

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

std::int64_t positive(std::string_view text, std::int64_t cap) {
    std::int64_t result = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && result > 0 &&
                result <= cap,
            "invalid bounded probe coordinate");
    return result;
}

std::string insert_sql(std::int64_t rows, std::int64_t width) {
    std::string sql = "INSERT INTO sample VALUES ";
    for (std::int64_t row = 0; row < rows; ++row) {
        sql += row == 0 ? '(' : ',';
        if (row != 0) {
            sql += '(';
        }
        for (std::int64_t column = 0; column < width; ++column) {
            if (column != 0) {
                sql += ',';
            }
            sql += '?';
        }
        sql += ')';
    }
    return sql;
}

std::int64_t cell(std::int64_t row, std::int64_t column) noexcept {
    const auto value = row + column * 17;
    return column % 2 == 0 ? value : -value;
}

void verify_row(const Row& row, std::int64_t id, std::int64_t width) {
    require(std::cmp_equal(row.values.size(), width), "row width differs");
    for (std::int64_t column = 0; column < width; ++column) {
        const auto* value = std::get_if<std::int64_t>(&row.values[static_cast<std::size_t>(column)]);
        require(value && *value == cell(id, column), "stored cell differs from exact oracle");
    }
}

void verify_native(const std::filesystem::path& path, std::int64_t rows, std::int64_t width) {
    const auto file = take(paged::File::open(path));
    auto epoch = take(file->pin_root_epoch());
    auto cursor = take(detail::PagedTableCursor::open(std::move(epoch), "sample", *file));
    for (std::int64_t row = 1; row <= rows; ++row) {
        const auto actual = take(cursor.next());
        require(actual.has_value(), "native cursor ended before all expected rows");
        verify_row(*actual, row, width);
    }
    require(!take(cursor.next()), "native cursor exceeded admitted rows");
}

/// The created file descriptor keeps its original identity-qualified staging name.
std::filesystem::path staged_main_name(const std::filesystem::path& path) {
    paged::PageImage image;
    std::ifstream input(path, std::ios::binary);
    input.read(reinterpret_cast<char*>(image.data()), static_cast<std::streamsize>(image.size()));
    require(input.good(), "cannot read created anchor");
    const auto anchor = take(paged::decode_anchor(image));
    return path.parent_path() / (".glifistore-paged-stage-" + std::to_string(anchor.identity.low) + "-" +
                                 std::to_string(anchor.identity.high));
}

/// Capture actual native requests and the exact reached header/footer at the first WAL synchronization.
/// The independent reads serve a non-timed protocol witness and do not enter the native event observer.
struct ProtocolWitness {
    const std::filesystem::path& main_path;
    const std::filesystem::path& wal_path;
    const std::filesystem::path& staged_path;
    std::uint64_t wal_write_bytes = 0;
    std::uint64_t main_write_bytes = 0;
    std::uint64_t private_write_bytes = 0;
    std::uint64_t private_read_bytes = 0;
    std::uint64_t wal_read_bytes = 0;
    std::uint64_t main_read_bytes = 0;
    std::uint64_t wal_extent = 0;
    std::uint64_t private_syncs = 0;
    std::array<char, 8> sync_order{};
    std::size_t sync_count = 0;
    bool sync_overflow = false;
    bool marker_captured = false;
    paged::WalHeaderImage header{};
    paged::WalFooterImage footer{};

    void capture_marker() noexcept {
        try {
            wal_extent = std::filesystem::file_size(wal_path);
            if (wal_extent < header.size() + footer.size()) {
                return;
            }
            std::ifstream input(wal_path, std::ios::binary);
            input.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
            input.seekg(-static_cast<std::streamoff>(footer.size()), std::ios::end);
            input.read(reinterpret_cast<char*>(footer.data()), static_cast<std::streamsize>(footer.size()));
            marker_captured = input.good();
        } catch (const std::exception&) {
            marker_captured = false;
        }
    }

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& self = *static_cast<ProtocolWitness*>(context);
        if (event.boundary != fault::Boundary::before) {
            return {};
        }
        const auto wal = event.path == self.wal_path;
        const auto main = event.path == self.main_path || event.path == self.staged_path;
        if (!wal && !main) {
            if (event.operation == fault::Operation::write) {
                self.private_write_bytes += event.requested;
            } else if (event.operation == fault::Operation::read) {
                self.private_read_bytes += event.requested;
            } else if (event.operation == fault::Operation::sync) {
                ++self.private_syncs;
            }
            return {};
        }
        if (event.operation == fault::Operation::write) {
            (wal ? self.wal_write_bytes : self.main_write_bytes) += event.requested;
        } else if (event.operation == fault::Operation::read) {
            (wal ? self.wal_read_bytes : self.main_read_bytes) += event.requested;
        } else if (event.operation == fault::Operation::sync) {
            if (wal && self.wal_write_bytes != 0 && self.sync_count == 0) {
                self.capture_marker();
            }
            if (self.sync_count < self.sync_order.size()) {
                self.sync_order[self.sync_count++] = wal ? 'W' : 'M';
            } else {
                self.sync_overflow = true;
            }
        }
        return {};
    }

    static void emit_hex(std::span<const std::byte> bytes) {
        constexpr std::string_view digits = "0123456789abcdef";
        for (const auto byte : bytes) {
            const auto value = std::to_integer<std::uint8_t>(byte);
            std::cout << digits[value >> 4] << digits[value & 15U];
        }
    }

    void emit(std::string_view mode, bool auto_available) const {
        require(marker_captured && !sync_overflow,
                "native protocol witness missing a bounded marker or event");
        const auto descriptor = take(paged::decode_wal_header(header));
        const auto ending = take(paged::decode_wal_footer(footer));
        const bool cow =
            mode == "cow" || (mode == "default" && auto_available && descriptor.frame_count >= 4096);
        require(ending.generation == descriptor.target.generation &&
                    ending.frame_count == descriptor.frame_count && descriptor.cow_intent() == cow &&
                    std::string_view(sync_order.data(), sync_count) == "WMW" &&
                    wal_write_bytes == wal_extent &&
                    (!cow || wal_extent == paged::kWalHeaderBytes + paged::kWalFooterBytes),
                "native COW dispatch, geometry or synchronization order differs");
        std::cout << "\"wal_write_bytes\":" << wal_write_bytes << ",\"main_write_bytes\":" << main_write_bytes
                  << ",\"private_write_bytes\":" << private_write_bytes
                  << ",\"private_read_bytes\":" << private_read_bytes
                  << ",\"wal_read_bytes\":" << wal_read_bytes << ",\"main_read_bytes\":" << main_read_bytes
                  << ",\"auto_available\":" << (auto_available ? "true" : "false")
                  << ",\"private_syncs\":" << private_syncs << ",\"wal_extent_at_sync\":" << wal_extent
                  << ",\"sync_order\":\"" << std::string_view(sync_order.data(), sync_count)
                  << "\",\"header_hex\":\"";
        emit_hex(header);
        std::cout << "\",\"footer_hex\":\"";
        emit_hex(footer);
        std::cout << '"';
    }
};

template <class Options = DatabaseOptions>
void run(const std::filesystem::path& path, std::string_view mode, std::int64_t rows, std::int64_t width) {
    const auto wal = std::filesystem::path(path.string() + ".wal");
    {
        Options options{.max_workers = 1, .enable_cow_commit = mode == "cow"};
        constexpr bool auto_available = requires(Options value) { value.enable_large_cow_commit = true; };
        if constexpr (auto_available) {
            options.enable_large_cow_commit = mode == "default";
        }
        const auto owner = take(Database::open(path, options));
        std::string schema = "CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL";
        for (std::int64_t column = 1; column < width; ++column) {
            schema += ",v" + std::to_string(column) + " BIGINT NOT NULL";
        }
        schema += ')';
        take(owner.execute(schema));
        take(owner.checkpoint());
        auto transaction = take(owner.begin_transaction());
        constexpr std::int64_t batch = 32;
        const auto full_sql = insert_sql(batch, width);
        std::vector<Value> values;
        values.reserve(static_cast<std::size_t>(batch * width));
        for (std::int64_t offset = 0; offset < rows;) {
            const auto count = std::min(batch, rows - offset);
            values.clear();
            for (std::int64_t row = offset + 1; row <= offset + count; ++row) {
                for (std::int64_t column = 0; column < width; ++column) {
                    values.emplace_back(cell(row, column));
                }
            }
            const auto sql = count == batch ? full_sql : insert_sql(count, width);
            require(std::cmp_equal(take(transaction.execute(sql, values)).affected_rows, count),
                    "bulk insert cardinality differs");
            offset += count;
        }
        const auto staged_path = staged_main_name(path);
        ProtocolWitness witness{path, wal, staged_path};
        fault::Observer observer{&witness, ProtocolWitness::observe, true};
        {
            const fault::ObserverScope scope(observer);
            take(transaction.commit());
        }
        require(std::filesystem::file_size(wal) == 0, "successful publication must retire the marker");
        std::cout << "{\"mode\":\"" << mode << "\",\"rows\":" << rows << ",\"columns\":" << width
                  << ",\"main_bytes\":" << std::filesystem::file_size(path) << ',';
        witness.emit(mode, auto_available);
        take(owner.checkpoint());
    }
    {
        const auto reopened = take(Database::open(path, {.max_workers = 1}));
        require(take(reopened.query("SELECT COUNT(*) FROM sample")).rows.at(0).values.at(0) == Value{rows},
                "reopened SQL count differs");
        for (const auto id : std::array<std::int64_t, 3>{1, rows / 2 + 1, rows}) {
            const auto result = take(reopened.query("SELECT * FROM sample WHERE id=" + std::to_string(id)));
            require(result.rows.size() == 1, "reopened SQL point differs");
            verify_row(result.rows.front(), id, width);
        }
    }
    verify_native(path, rows, width);
    std::cout << ",\"oracle\":\"all-cells-verified\"}\n";
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 5, "usage: bulk-native-probe default|ordinary|cow rows columns unused-path");
    const std::string_view mode(argv[1]);
    require(mode == "default" || mode == "ordinary" || mode == "cow", "unknown probe mode");
    const std::filesystem::path path(argv[4]);
    require(!std::filesystem::exists(path), "probe requires a private unused database path");
    run(path, mode, positive(argv[2], 1'000'000), positive(argv[3], 30));
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
