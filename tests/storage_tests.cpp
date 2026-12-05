// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/snapshot_file.hpp"
#include "scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::storage::Snapshot;
using glifistore::storage::SnapshotFile;
using glifistore::storage::SnapshotPageUpdate;
using glifistore::storage::SnapshotPatch;
constexpr std::uint64_t kPageBytes = 16384;
constexpr std::size_t kWalHeaderBytes = 128;
constexpr std::size_t kFrameBytes = 16400;
constexpr std::size_t kMaximumPayloadBytes = 320 * 1024 * 1024;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Converts an unexpected failure into a test diagnostic.
void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

struct Scratch {
    glifistore::test::ScratchDirectory root;

    /// Builds a database path under the fixture’s private directory.
    std::filesystem::path path(std::string_view name) const {
        return root.path() / (std::string{name} + ".gsdb");
    }
};

/// Creates the byte sequence used by the fixture comparisons.
std::vector<std::byte> bytes(std::string_view text) {
    std::vector<std::byte> result;
    for (const char character : text) {
        result.push_back(static_cast<std::byte>(character));
    }
    return result;
}

/// Loads the persisted image as raw bytes for comparison.
std::vector<std::byte> read_file(const std::filesystem::path& path) {
    const auto length = std::filesystem::file_size(path);
    require(length <= 2 * 1024 * 1024, "test reads stay bounded");
    std::vector<std::byte> result(static_cast<std::size_t>(length));
    std::ifstream stream{path, std::ios::binary};
    stream.read(reinterpret_cast<char*>(result.data()), static_cast<std::streamsize>(result.size()));
    require(stream.good() || (result.empty() && stream.eof()), "read test file");
    return result;
}

/// Writes the exact bytes selected by the fixture.
void write_file(const std::filesystem::path& path, std::span<const std::byte> data) {
    std::ofstream stream{path, std::ios::binary | std::ios::trunc};
    stream.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    require(stream.good(), "write test file");
}

/// Assembles a little-endian fixture field from its bytes.
std::uint64_t load(std::span<const std::byte> data, std::size_t offset, std::size_t width = 8) {
    std::uint64_t result = 0;
    for (std::size_t index = 0; index != width; ++index) {
        result += static_cast<std::uint64_t>(std::to_integer<unsigned char>(data[offset + index]))
                  << (8 * index);
    }
    return result;
}

/// Stores a little-endian fixture field one byte at a time.
void store(std::span<std::byte> data, std::size_t offset, std::uint64_t value, std::size_t width = 8) {
    for (std::size_t index = 0; index != width; ++index) {
        data[offset + index] = static_cast<std::byte>(value & 255U);
        value >>= 8;
    }
}

/// Computes the independent CRC byte by byte for comparison with the native path.
std::uint32_t checksum(std::span<const std::byte> data) {
    std::uint32_t crc = ~std::uint32_t{0};
    for (const auto byte : data) {
        crc ^= std::to_integer<std::uint8_t>(byte);
        for (unsigned bit = 0; bit != 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1U) != 0 ? 0x82f63b78U : 0U);
        }
    }
    return ~crc;
}

/// Assembles checked fixture WAL bytes from the supplied snapshot payload.
std::vector<std::byte> make_wal(std::span<const std::byte> main, std::uint64_t generation,
                                std::span<const std::byte> payload) {
    const auto count = (payload.size() + kPageBytes - 1) / kPageBytes;
    std::vector<std::byte> wal(kWalHeaderBytes + count * kFrameBytes + 32);
    const auto magic = bytes("GLIFW002");
    std::copy(magic.begin(), magic.end(), wal.begin());
    store(wal, 8, 2, 4);
    store(wal, 12, kPageBytes, 4);
    store(wal, 16, generation - 1);
    store(wal, 24, generation);
    store(wal, 32, load(main, 32));
    store(wal, 40, payload.size());
    store(wal, 48, load(main, 40, 4), 4);
    store(wal, 52, checksum(payload), 4);
    store(wal, 56, count);
    std::copy(main.begin() + 48, main.begin() + 64, wal.begin() + 64);
    store(wal, 80, checksum(std::span{wal}.first(kWalHeaderBytes)), 4);
    for (std::size_t page = 0; page != count; ++page) {
        auto frame = std::span{wal}.subspan(kWalHeaderBytes + page * kFrameBytes, kFrameBytes);
        store(frame, 0, page);
        const auto offset = page * static_cast<std::size_t>(kPageBytes);
        const auto length = std::min(static_cast<std::size_t>(kPageBytes), payload.size() - offset);
        std::copy_n(payload.begin() + static_cast<std::ptrdiff_t>(offset), length, frame.begin() + 16);
        store(frame, 8, checksum(frame), 4);
    }
    auto footer = std::span{wal}.last(32);
    const auto commit_magic = bytes("GLIFC002");
    std::copy(commit_magic.begin(), commit_magic.end(), footer.begin());
    store(footer, 8, generation);
    store(footer, 16, count);
    store(footer, 24, load(wal, 80, 4), 4);
    store(footer, 28, checksum(footer), 4);
    return wal;
}

/// Adds the WAL suffix to address the sidecar of this fixture.
std::filesystem::path wal_path(std::filesystem::path path) {
    path += ".wal";
    return path;
}

/// Recomputes the WAL metadata checksum after a controlled edit.
void reseal_wal(std::vector<std::byte>& wal) {
    store(wal, 80, 0, 4);
    store(wal, 80, checksum(std::span{wal}.first(kWalHeaderBytes)), 4);
    auto footer = std::span{wal}.last(32);
    store(footer, 24, load(wal, 80, 4), 4);
    store(footer, 28, 0, 4);
    store(footer, 28, checksum(footer), 4);
}

/// Recomputes the checksum of the modified fixture frame.
void reseal_frame(std::vector<std::byte>& wal, std::size_t index) {
    auto frame = std::span{wal}.subspan(kWalHeaderBytes + index * kFrameBytes, kFrameBytes);
    store(frame, 8, 0, 4);
    store(frame, 8, checksum(frame), 4);
}

/// Builds a WAL variant containing the selected original frames.
std::vector<std::byte> select_frames(std::span<const std::byte> original,
                                     std::initializer_list<std::size_t> selected) {
    std::vector<std::byte> result(kWalHeaderBytes + selected.size() * kFrameBytes + 32);
    std::copy_n(original.begin(), kWalHeaderBytes, result.begin());
    std::size_t next = kWalHeaderBytes;
    for (const auto index : selected) {
        std::copy_n(original.begin() + static_cast<std::ptrdiff_t>(kWalHeaderBytes + index * kFrameBytes),
                    kFrameBytes, result.begin() + static_cast<std::ptrdiff_t>(next));
        next += kFrameBytes;
    }
    std::copy(original.end() - 32, original.end(), result.end() - 32);
    store(result, 56, selected.size());
    store(std::span{result}.last(32), 16, selected.size());
    reseal_wal(result);
    return result;
}

/// Checks exclusive open, mirrored root bytes and successive snapshot commits against an independent fixture.
void round_trip_and_exclusive_lock(const Scratch& scratch) {
    const auto path = scratch.path("round-trip");
    auto database = take(SnapshotFile::open(path));
    auto empty = take(database->read());
    require(empty.generation == 0 && empty.payload.empty(), "new snapshot starts empty");
    auto duplicate = SnapshotFile::open(path);
    require(!duplicate && duplicate.error().code == ErrorCode::busy, "second owner is rejected");
    const auto first = bytes("123456789");
    success(database->commit(first, 1));
    auto wrong_generation = database->commit(bytes("wrong"), 3);
    require(!wrong_generation && wrong_generation.error().code == ErrorCode::conflict,
            "generation must be an immediate successor");
    require(take(database->read()).payload == first, "rejected commit preserves current state");
    database.reset();
    auto raw = read_file(path);
    require(load(raw, 40, 4) == 0xe3069283U, "CRC32C standard check vector");
    // Construct the legacy root independently of the production width/offset codecs.
    std::vector<std::byte> expected_header(static_cast<std::size_t>(kPageBytes));
    const auto main_magic = bytes("GLIFR002");
    std::copy(main_magic.begin(), main_magic.end(), expected_header.begin());
    store(expected_header, 8, 2, 4);
    store(expected_header, 12, kPageBytes, 4);
    store(expected_header, 16, 1);
    store(expected_header, 24, 2 * kPageBytes);
    store(expected_header, 32, first.size());
    store(expected_header, 40, checksum(first), 4);
    std::copy(raw.begin() + 48, raw.begin() + 64, expected_header.begin() + 48);
    store(expected_header, 44, checksum(expected_header), 4);
    require(std::equal(expected_header.begin(), expected_header.end(), raw.begin()),
            "root encoding stays byte-compatible with the independent legacy layout");
    require(std::equal(raw.begin(), raw.begin() + kPageBytes, raw.begin() + kPageBytes),
            "acknowledged superblocks mirror the same root");
    require(std::filesystem::file_size(wal_path(path)) == 0, "successful checkpoint clears WAL");
    database = take(SnapshotFile::open(path));
    require(take(database->read()).generation == 1 && take(database->read()).payload == first,
            "committed snapshot reopens");
    success(database->commit(bytes("next snapshot"), 2));
    database.reset();
    database = take(SnapshotFile::open(path));
    require(take(database->read()).payload == bytes("next snapshot"), "successor replaces logical snapshot");
    success(database->commit({}, 3));
    database.reset();
    database = take(SnapshotFile::open(path));
    require(take(database->read()).payload.empty() && take(database->read()).generation == 3,
            "empty committed payload has a valid generation");
}

/// Checks that committed payload corruption is rejected instead of falling back.
void redundant_superblock_and_payload_corruption(const Scratch& scratch) {
    const auto path = scratch.path("redundant");
    auto database = take(SnapshotFile::open(path));
    success(database->commit(bytes("protected data"), 1));
    database.reset();
    auto raw = read_file(path);
    raw[100] ^= std::byte{1};
    write_file(path, raw);
    database = take(SnapshotFile::open(path));
    require(take(database->read()).payload == bytes("protected data"), "one damaged superblock is tolerated");
    database.reset();
    raw[static_cast<std::size_t>(load(raw, kPageBytes + 24))] ^= std::byte{1};
    write_file(path, raw);
    const auto corrupted = SnapshotFile::open(path);
    require(!corrupted && corrupted.error().code == ErrorCode::corruption,
            "committed payload corruption is rejected instead of falling back");
}

/// Checks complete WAL recovers the successor.
void complete_wal_recovery_and_idempotence(const Scratch& scratch) {
    const auto path = scratch.path("replay");
    auto database = take(SnapshotFile::open(path));
    database.reset();
    const auto payload = bytes("durable intent without checkpoint");
    const auto wal = make_wal(read_file(path), 1, payload);
    write_file(wal_path(path), wal);
    database = take(SnapshotFile::open(path));
    require(take(database->read()).generation == 1 && take(database->read()).payload == payload,
            "complete WAL recovers the successor");
    database.reset();
    write_file(wal_path(path), wal);
    database = take(SnapshotFile::open(path));
    require(take(database->read()).generation == 1 && take(database->read()).payload == payload,
            "checkpointed WAL replay is idempotent");
    require(std::filesystem::file_size(wal_path(path)) == 0, "recovery retires WAL after checkpoint");
}

/// Checks replay installs all full batches and the short final batch.
void complete_wal_recovery_checks_all_batches(const Scratch& scratch) {
    const auto path = scratch.path("replay-many-frames");
    take(SnapshotFile::open(path)).reset();
    const auto main = read_file(path);
    std::vector<std::byte> payload(10 * kPageBytes + 33);
    for (std::size_t offset = 0; offset < payload.size(); ++offset) {
        payload[offset] = static_cast<std::byte>((offset / 97) % 251);
    }
    const auto archive = make_wal(main, 1, payload);
    const auto check_rejection = [&](const std::vector<std::byte>& wal) {
        write_file(wal_path(path), wal);
        const auto opened = SnapshotFile::open(path);
        require(!opened && opened.error().code == ErrorCode::corruption && read_file(path) == main &&
                    read_file(wal_path(path)) == wal,
                "replay rejects the invalid frame without installing an earlier batch");
    };

    auto invalid = archive;
    store(invalid, kWalHeaderBytes + 4 * kFrameBytes, 3);
    reseal_frame(invalid, 4);
    check_rejection(invalid);
    invalid = archive;
    invalid[kWalHeaderBytes + 11 * kFrameBytes - 1] = std::byte{1};
    reseal_frame(invalid, 10);
    check_rejection(invalid);

    write_file(wal_path(path), archive);
    const auto opened = take(SnapshotFile::open(path));
    const auto snapshot = take(opened->read());
    require(snapshot.generation == 1 && snapshot.payload == payload && read_file(wal_path(path)).empty(),
            "replay installs all full batches and the short final batch");
}

/// Retires incomplete WAL only when it binds the selected base and preserves rejected files.
void incomplete_wal_is_uncommitted(const Scratch& scratch) {
    const auto path = scratch.path("incomplete");
    take(SnapshotFile::open(path)).reset();
    const auto initial = read_file(path);
    {
        auto database = take(SnapshotFile::open(path));
        success(database->commit(bytes("old"), 1));
    }
    const auto checkpoint = read_file(path);
    const auto next = make_wal(checkpoint, 2, bytes("new"));
    for (const auto length : {std::size_t{65}, kWalHeaderBytes, kWalHeaderBytes + 1, next.size() - 1}) {
        write_file(wal_path(path), std::span{next}.first(length));
        auto database = take(SnapshotFile::open(path));
        const auto snapshot = take(database->read());
        database.reset();
        require(snapshot.generation == 1 && snapshot.payload == bytes("old"),
                "an admitted incomplete WAL preserves the checkpoint");
        require(read_file(path) == checkpoint && read_file(wal_path(path)).empty(),
                "retiring an admitted incomplete WAL leaves the main file intact");
    }

    auto different_crc = next;
    store(different_crc, 48, load(different_crc, 48, 4) ^ 1U, 4);
    reseal_wal(different_crc);
    // The old WAL descriptor's target is the current checkpoint, but its
    // base is not. Only complete WAL recovery can admit the target root.
    const auto previous = make_wal(initial, 1, bytes("old"));
    const std::array<std::span<const std::byte>, 2> unbound{previous, different_crc};
    for (const auto wal : unbound) {
        const auto prefix = wal.first(kWalHeaderBytes + 1);
        write_file(wal_path(path), prefix);
        const auto rejected = SnapshotFile::open(path);
        require(!rejected && rejected.error().code == ErrorCode::corruption,
                "incomplete WAL needs the selected base descriptor");
        require(read_file(path) == checkpoint && std::ranges::equal(read_file(wal_path(path)), prefix),
                "inconsistent incomplete WAL leaves both files intact");
    }
}

/// Checks that damaged complete commit marker fails closed.
void damaged_complete_wal_fails_closed(const Scratch& scratch) {
    const auto path = scratch.path("damaged-wal");
    auto database = take(SnapshotFile::open(path));
    database.reset();
    const auto main = read_file(path);
    const auto original = make_wal(main, 1, bytes("new"));
    auto wal = original;
    wal[kWalHeaderBytes + 16] ^= std::byte{1};
    write_file(wal_path(path), wal);
    auto result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption,
            "committed WAL payload checksum is checked");
    wal = original;
    wal.back() ^= std::byte{1};
    write_file(wal_path(path), wal);
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption,
            "damaged complete commit marker fails closed");
    wal = original;
    wal.push_back(std::byte{});
    write_file(wal_path(path), wal);
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption, "trailing bytes in WAL fail closed");
    wal = make_wal(read_file(path), 4, bytes("skipped generation"));
    write_file(wal_path(path), wal);
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption, "non-successor WAL fails closed");
    require(read_file(wal_path(path)) == wal, "rejected recovery retains evidence");

    wal = original;
    const auto foreign_magic = bytes("GLIFW001");
    std::copy(foreign_magic.begin(), foreign_magic.end(), wal.begin());
    store(wal, 8, 1, 4);
    reseal_wal(wal);
    wal.resize(kWalHeaderBytes);
    write_file(wal_path(path), wal);
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption,
            "a header-sized WAL with foreign magic and version is rejected");
    require(read_file(path) == main && read_file(wal_path(path)) == wal,
            "unknown WAL format preserves both files");
}

/// Checks that foreign database identity is rejected.
void foreign_or_divergent_wal_fails_closed(const Scratch& scratch) {
    const auto path = scratch.path("foreign-wal");
    const auto foreign_path = scratch.path("foreign-database");
    auto database = take(SnapshotFile::open(path));
    success(database->commit(bytes("committed"), 1));
    database.reset();
    auto foreign = take(SnapshotFile::open(foreign_path));
    foreign.reset();
    auto wal = make_wal(read_file(foreign_path), 2, bytes("foreign"));
    write_file(wal_path(path), wal);
    auto result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption, "foreign database identity is rejected");
    wal = make_wal(read_file(path), 1, bytes("different committed payload"));
    write_file(wal_path(path), wal);
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption,
            "same-generation disagreement is rejected");
}

/// Checks that preexisting empty file is not initialized.
void malformed_main_files_and_limits(const Scratch& scratch) {
    auto result = SnapshotFile::open({});
    require(!result && result.error().code == ErrorCode::invalid_argument, "empty path is rejected");
    const auto path = scratch.path("malformed");
    write_file(path, {});
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption,
            "preexisting empty file is not initialized");
    std::filesystem::remove(path);
    auto database = take(SnapshotFile::open(path));
    const auto baseline = read_file(path);
    {
        // The rejected size must be checked before accessing any payload byte.
        const auto oversized = std::make_unique_for_overwrite<std::byte[]>(kMaximumPayloadBytes + 1);
        const auto rejected = database->commit(std::span(oversized.get(), kMaximumPayloadBytes + 1), 2);
        require(!rejected && rejected.error().code == ErrorCode::limit,
                "oversized payload is rejected before checking generation or starting I/O");
    }
    require(read_file(path) == baseline && std::filesystem::file_size(wal_path(path)) == 0,
            "payload rejection preserves the main file and WAL");
    success(database->commit(bytes("x"), 1));
    database.reset();
    std::filesystem::resize_file(path, 2 * kPageBytes);
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption,
            "truncated committed payload is rejected");
}

/// Checks that generation wrap is rejected.
void generation_overflow_is_rejected(const Scratch& scratch) {
    const auto path = scratch.path("overflow");
    auto database = take(SnapshotFile::open(path));
    success(database->commit(bytes("last generation"), 1));
    database.reset();
    auto raw = read_file(path);
    for (std::size_t slot = 0; slot != 2; ++slot) {
        auto header = std::span{raw}.subspan(slot * kPageBytes, kPageBytes);
        store(header, 16, std::numeric_limits<std::uint64_t>::max());
        store(header, 44, 0, 4);
        store(header, 44, checksum(header), 4);
    }
    write_file(path, raw);
    database = take(SnapshotFile::open(path));
    const auto result = database->commit(bytes("wrap"), 0);
    require(!result && result.error().code == ErrorCode::conflict, "generation wrap is rejected");
}

/// Checks that valid-CRC invalid extent must reject before unsafe indexing or allocation.
void checksum_valid_extent_boundaries(const Scratch& scratch) {
    const auto path = scratch.path("extent-boundaries");
    {
        auto file = take(SnapshotFile::open(path));
        success(file->commit(bytes("bounded payload"), 1));
    }
    const auto baseline = read_file(path);
    constexpr std::uint64_t maximum_file = 1024 * 1024 * 1024;
    const std::array<std::pair<std::uint64_t, std::uint64_t>, 9> invalid_extents{
        {{0, 15},
         {2 * kPageBytes - 1, 15},
         {2 * kPageBytes + 1, 15},
         {maximum_file + kPageBytes, 15},
         {std::numeric_limits<std::uint64_t>::max() - (kPageBytes - 1), 15},
         {2 * kPageBytes, kMaximumPayloadBytes + 1},
         {maximum_file, 1},
         {2 * kPageBytes, std::numeric_limits<std::uint64_t>::max()},
         {3 * kPageBytes, 15}}};
    for (const auto& [offset, length] : invalid_extents) {
        auto malformed = baseline;
        for (std::size_t slot = 0; slot < 2; ++slot) {
            auto header = std::span(malformed).subspan(slot * kPageBytes, kPageBytes);
            store(header, 24, offset);
            store(header, 32, length);
            store(header, 44, 0, 4);
            store(header, 44, checksum(header), 4);
        }
        write_file(path, malformed);
        const auto opened = SnapshotFile::open(path);
        require(!opened && opened.error().code == ErrorCode::corruption,
                "valid-CRC invalid extent must reject before unsafe indexing or allocation");
        require(read_file(path) == malformed && std::filesystem::file_size(wal_path(path)) == 0,
                "rejected extent preserves main evidence and the empty WAL");
    }
}

/// Checks the highest admitted WAL extent before reading frames or allocating a target.
void checksum_valid_wal_extent_boundaries(const Scratch& scratch) {
    const auto path = scratch.path("wal-extent-boundaries");
    const auto sidecar = wal_path(path);
    const auto payload = bytes("committed base");
    {
        auto file = take(SnapshotFile::open(path));
        success(file->commit(payload, 1));
    }
    const auto baseline = read_file(path);
    constexpr auto maximum_pages = kMaximumPayloadBytes / kPageBytes;
    constexpr auto maximum_wal_bytes = kWalHeaderBytes + maximum_pages * kFrameBytes + 32;
    auto wal = make_wal(baseline, 2, bytes("pending target"));
    store(wal, 40, kMaximumPayloadBytes);
    store(wal, 56, maximum_pages);
    reseal_wal(wal);
    write_file(sidecar, std::span{wal}.first(kWalHeaderBytes));
    std::filesystem::resize_file(sidecar, maximum_wal_bytes - 1);
    {
        auto file = take(SnapshotFile::open(path));
        const auto recovered = take(file->read());
        require(recovered.generation == 1 && recovered.payload == payload,
                "the maximum-sized descriptor with an incomplete WAL retains the base");
    }
    require(read_file(path) == baseline && std::filesystem::file_size(sidecar) == 0,
            "the admitted incomplete WAL retires without changing the main file");

    constexpr std::array invalid_fields{std::pair<std::size_t, std::uint64_t>{40, kMaximumPayloadBytes + 1},
                                        std::pair<std::size_t, std::uint64_t>{56, maximum_pages + 1}};
    for (const auto& [offset, oversized] : invalid_fields) {
        auto malformed = wal;
        store(malformed, offset, oversized);
        reseal_wal(malformed);
        malformed.resize(kWalHeaderBytes);
        write_file(sidecar, malformed);
        const auto opened = SnapshotFile::open(path);
        require(!opened && opened.error().code == ErrorCode::corruption,
                "a checksummed WAL header beyond the payload or frame bound is rejected");
        require(read_file(path) == baseline && read_file(sidecar) == malformed,
                "the rejected WAL descriptor preserves both files");
    }

    write_file(sidecar, std::span{wal}.first(kWalHeaderBytes));
    std::filesystem::resize_file(sidecar, maximum_wal_bytes + 1);
    const auto opened = SnapshotFile::open(path);
    require(!opened && opened.error().code == ErrorCode::corruption &&
                opened.error().message == "WAL exceeds the page format limit",
            "a WAL one byte above its physical bound is rejected before reading the header");
    require(read_file(path) == baseline && std::filesystem::file_size(sidecar) == maximum_wal_bytes + 1,
            "the oversized WAL is preserved");
}

/// Checks new all-zero logical page never inherits stale retained tail bytes.
void incremental_pages_and_retained_tail(const Scratch& scratch) {
    const auto path = scratch.path("incremental-pages");
    auto database = take(SnapshotFile::open(path));
    std::vector<std::byte> payload(3 * kPageBytes, std::byte{0x71});
    success(database->commit(payload, 1));
    const auto initial = read_file(path);
    payload[kPageBytes + 19] = std::byte{0x39};
    success(database->commit(payload, 2));
    const auto changed = read_file(path);
    require(changed.size() == initial.size(), "fixed-size update does not append a full payload");
    require(std::equal(initial.begin() + 2 * kPageBytes, initial.begin() + 3 * kPageBytes,
                       changed.begin() + 2 * kPageBytes) &&
                std::equal(initial.begin() + 4 * kPageBytes, initial.end(), changed.begin() + 4 * kPageBytes),
            "unmodified logical pages retain their exact bytes");
    success(database->commit(payload, 3));
    require(read_file(path).size() == initial.size(), "identical payload advances generation without growth");
    payload.resize(kPageBytes + 1);
    success(database->commit(payload, 4));
    auto raw = read_file(path);
    require(raw.size() == initial.size() && raw[4 * kPageBytes] == std::byte{0x71},
            "shrink retains an invisible physical high-water tail");
    require(std::all_of(raw.begin() + 3 * kPageBytes + 1, raw.begin() + 4 * kPageBytes,
                        [](std::byte byte) { return byte == std::byte{}; }),
            "shrunk final page has canonical zero padding");
    payload.resize(3 * kPageBytes);
    success(database->commit(payload, 5));
    database.reset();
    database = take(SnapshotFile::open(path));
    require(take(database->read()).payload == payload,
            "new all-zero logical page never inherits stale retained tail bytes");
    success(database->commit({}, 6));
    database.reset();
    database = take(SnapshotFile::open(path));
    require(take(database->read()).payload.empty() && std::filesystem::file_size(path) == initial.size(),
            "empty snapshot retains bounded capacity and reopens");
}

/// Checks that owned shrink restores canonical padding and reopens.
void owned_commit_preserves_input_and_canonical_padding(const Scratch& scratch) {
    const auto path = scratch.path("owned-commit");
    auto database = take(SnapshotFile::open(path));
    const auto initial = bytes("owned");
    success(database->commit(initial, 1));
    const auto before = read_file(path);

    Snapshot candidate{3, initial};
    candidate.payload.resize(13);
    const auto extended = candidate.payload;
    const auto rejected = database->commit_owned(std::move(candidate));
    require(!rejected && rejected.error().code == ErrorCode::conflict && candidate.generation == 3 &&
                candidate.payload == extended,
            "rejected owned commit preserves the candidate");
    require(read_file(path) == before && std::filesystem::file_size(wal_path(path)) == 0,
            "rejected owned commit preserves both files");

    candidate.generation = 2;
    success(database->commit_owned(std::move(candidate)));
    const auto grown = take(database->read());
    require(grown.generation == 2 && grown.payload == extended, "owned commit publishes zero growth");
    success(database->commit_owned(Snapshot{3, initial}));

    auto nonzero = extended;
    nonzero.back() = std::byte{0x71};
    success(database->commit_owned(Snapshot{4, nonzero}));
    const auto grown_file = read_file(path);
    const auto last_data_byte = 2 * kPageBytes + nonzero.size() - 1;
    require(last_data_byte < grown_file.size() && grown_file[last_data_byte] == nonzero.back(),
            "growth into padding persists new nonzero bytes");
    success(database->commit_owned(Snapshot{5, initial}));
    database.reset();
    database = take(SnapshotFile::open(path));
    const auto reopened = take(database->read());
    require(reopened.generation == 5 && reopened.payload == initial,
            "owned shrink restores canonical padding and reopens");
}

/// Checks borrowed retirement against both live cache representations and exact reopened bytes.
void borrowed_same_extent_cache(const Scratch& scratch) {
    const auto path = scratch.path("borrowed-same-extent-cache");
    auto file = take(SnapshotFile::open(path));
    std::vector<std::byte> payload(3 * kPageBytes + 19, std::byte{0x24});
    success(file->commit_owned(Snapshot{1, payload}));
    success(file->commit(payload, 2));
    const auto unchanged = take(file->read());
    require(unchanged.generation == 2 && unchanged.payload == payload,
            "an unchanged borrowed commit advances the generation");

    payload.front() = std::byte{0x56};
    payload.back() = std::byte{0x7f};
    success(file->commit(payload, 3));
    const auto sparse = take(file->read());
    require(sparse.generation == 3 && sparse.payload == payload &&
                unchanged.payload.front() == std::byte{0x24} && unchanged.payload.back() == std::byte{0x24},
            "borrowed sparse retirement affects the cache and leaves earlier owning reads intact");

    file.reset();
    file = take(SnapshotFile::open(path));
    std::ranges::fill(payload, std::byte{0xe2});
    const auto rejected = file->commit(payload, 5);
    require(!rejected && rejected.error().code == ErrorCode::conflict &&
                take(file->read()).payload == sparse.payload,
            "a stale borrowed request cannot change the recovered cache");
    success(file->commit(payload, 4));
    auto expected = payload;
    payload.back() = std::byte{0x3d};
    require(take(file->read()).payload == expected, "borrowed retirement retains no caller buffer");
    file.reset();
    const auto reread = take(take(SnapshotFile::open(path))->read());
    require(reread.generation == 4 && reread.payload == expected &&
                std::filesystem::file_size(wal_path(path)) == 0,
            "recovered-cache replacement reopens at exactly the retired generation and payload");
}

/// Compares bounded checksum reuse and full-checksum fallback with an independent CRC.
void full_snapshot_sparse_checksum(const Scratch& scratch) {
    const auto path = scratch.path("full-snapshot-sparse-checksum");
    auto database = take(SnapshotFile::open(path));
    std::vector<std::byte> payload(24 * kPageBytes + 29, std::byte{0x3c});

    const auto commit_and_reopen = [&](std::uint64_t generation) {
        success(database->commit_owned(Snapshot{generation, payload}));
        const auto raw = read_file(path);
        const auto expected_crc = checksum(payload);
        require(load(raw, 40, 4) == expected_crc && load(raw, kPageBytes + 40, 4) == expected_crc &&
                    std::filesystem::file_size(wal_path(path)) == 0,
                "the retired checkpoint mirrors the independently computed target checksum");
        database.reset();
        database = take(SnapshotFile::open(path));
        const auto reopened = take(database->read());
        require(reopened.generation == generation && reopened.payload == payload,
                "the checkpoint reopens at the exact acknowledged generation and payload");
    };

    commit_and_reopen(1);
    commit_and_reopen(2);
    payload[3] = std::byte{0x11};
    payload[7 * kPageBytes] = std::byte{0x22};
    payload.back() = std::byte{0x33};
    commit_and_reopen(3);

    // Four modified pages exceed the three-page allowance for this extent.
    for (std::size_t page = 1; page <= 4; ++page) {
        payload[page * kPageBytes + 1] = std::byte{0x44};
    }
    commit_and_reopen(4);
    payload.push_back(std::byte{});
    commit_and_reopen(5);
}

/// Checks acknowledged fixed patch publishes exact payload and empties WAL.
void fixed_commit_matches_full_payload(const Scratch& scratch) {
    const auto path = scratch.path("fixed-patch");
    const auto reference_path = scratch.path("fixed-patch-reference");
    auto database = take(SnapshotFile::open(path));
    std::vector<std::byte> original(3 * kPageBytes + 11);
    for (std::size_t index = 0; index < original.size(); ++index) {
        original[index] = static_cast<std::byte>((index * 31 + index / 64) & 255U);
    }
    success(database->commit(original, 1));
    const auto baseline = read_file(path);
    write_file(reference_path, baseline);
    auto reference = take(SnapshotFile::open(reference_path));

    auto make_patch = [](std::span<const std::byte> payload, std::size_t offset) {
        SnapshotPatch patch{offset, {}, {}};
        std::ranges::copy(payload.subspan(offset, patch.before.size()), patch.before.begin());
        std::ranges::transform(patch.before, patch.after.begin(),
                               [](auto byte) { return byte ^ std::byte{0xa7}; });
        return patch;
    };
    const std::array edits{make_patch(original, kPageBytes - 3), make_patch(original, original.size() - 8)};
    const auto check_rejection = [&](std::span<const SnapshotPatch> patches, std::uint64_t generation,
                                     ErrorCode error) {
        const auto result = database->commit_fixed(patches, generation);
        require(!result && result.error().code == error, "fixed patch rejected before persistence");
        const auto current = take(database->read());
        require(current.generation == 1 && current.payload == original && read_file(path) == baseline &&
                    read_file(wal_path(path)).empty(),
                "rejected fixed patch preserves cache and persisted files");
    };
    check_rejection(edits, 3, ErrorCode::conflict);
    check_rejection({}, 2, ErrorCode::invalid_argument);
    const std::array too_many{edits[0], edits[1], edits[1]};
    check_rejection(too_many, 2, ErrorCode::invalid_argument);
    const std::array unordered{edits[1], edits[0]};
    check_rejection(unordered, 2, ErrorCode::invalid_argument);
    const std::array overlapping{edits[0], make_patch(original, kPageBytes + 1)};
    check_rejection(overlapping, 2, ErrorCode::invalid_argument);
    auto invalid = edits[1];
    ++invalid.offset;
    check_rejection(std::span{&invalid, 1}, 2, ErrorCode::invalid_argument);
    invalid.offset = std::numeric_limits<std::size_t>::max();
    check_rejection(std::span{&invalid, 1}, 2, ErrorCode::invalid_argument);
    invalid = edits[1];
    invalid.before.front() ^= std::byte{1};
    check_rejection(std::span{&invalid, 1}, 2, ErrorCode::conflict);

    auto target = original;
    const auto compare_target = [&](std::span<const SnapshotPatch> patches, std::uint64_t generation) {
        for (const auto& patch : patches) {
            std::ranges::copy(patch.after, std::span(target).subspan(patch.offset).begin());
        }
        success(database->commit_fixed(patches, generation));
        success(reference->commit_owned(Snapshot{generation, target}));
        const auto raw = read_file(path);
        require(load(raw, 40, 4) == checksum(target) && raw == read_file(reference_path),
                "fixed patch CRC and complete checkpoint match the reference and owning commit");
        const auto actual = take(database->read());
        require(actual.generation == generation && actual.payload == target &&
                    read_file(wal_path(path)).empty(),
                "acknowledged fixed patch publishes exact payload and empties WAL");
    };
    compare_target(edits, 2);
    const std::array adjacent{make_patch(target, 8), make_patch(target, 16)};
    compare_target(adjacent, 3);
    auto no_op = make_patch(target, target.size() - 8);
    no_op.after = no_op.before;
    compare_target(std::span{&no_op, 1}, 4);

    database.reset();
    database = take(SnapshotFile::open(path));
    const auto recovered = take(database->read());
    require(recovered.generation == 4 && recovered.payload == target, "fixed patch checkpoint reopens");
}

/// Checks page read produces exact logical data and canonical padding.
void page_images_match_full_payload(const Scratch& scratch) {
    const auto path = scratch.path("same-extent-pages");
    const auto reference_path = scratch.path("same-extent-reference");
    auto file = take(SnapshotFile::open(path));
    const auto empty = take(file->layout());
    require(empty.generation == 0 && empty.payload_bytes == 0, "new snapshot layout is empty");

    std::vector<std::byte> original(4 * kPageBytes + 11);
    for (std::size_t index = 0; index < original.size(); ++index) {
        original[index] = static_cast<std::byte>((index * 13 + index / 31) & 255U);
    }
    success(file->commit(original, 1));
    const auto prior = read_file(path);
    write_file(reference_path, prior);
    auto reference = take(SnapshotFile::open(reference_path));

    using Image = std::array<std::byte, kPageBytes>;
    Image first{};
    Image second{};
    Image unchanged{};
    Image last{};
    for (const auto& [page, output] : std::array{std::pair{0U, &first}, std::pair{1U, &second},
                                                 std::pair{3U, &unchanged}, std::pair{4U, &last}}) {
        output->fill(std::byte{0xf5});
        success(file->read_page(page, 1, *output));
        const auto offset = page * kPageBytes;
        const auto bytes = std::min<std::size_t>(kPageBytes, original.size() - offset);
        require(
            std::ranges::equal(std::span(*output).first(bytes), std::span(original).subspan(offset, bytes)) &&
                std::ranges::all_of(std::span(*output).subspan(bytes),
                                    [](auto byte) { return byte == std::byte{}; }),
            "page read produces exact logical data and canonical padding");
    }

    Image destination{};
    destination.fill(std::byte{0xf5});
    const auto sentinel = destination;
    const auto rejected_read = [&](std::uint64_t page, std::uint64_t gen, std::span<std::byte> output,
                                   ErrorCode code) {
        const auto result = file->read_page(page, gen, output);
        require(!result && result.error().code == code && destination == sentinel,
                "page read rejection leaves the destination untouched");
    };
    rejected_read(0, 0, destination, ErrorCode::conflict);
    rejected_read(5, 1, destination, ErrorCode::invalid_argument);
    rejected_read(0, 1, std::span(destination).first(kPageBytes - 1), ErrorCode::invalid_argument);

    first.back() ^= std::byte{0x11};
    second.front() ^= std::byte{0x20};
    last[10] ^= std::byte{0x34};
    const std::array updates{SnapshotPageUpdate{0, first}, SnapshotPageUpdate{1, second},
                             SnapshotPageUpdate{3, unchanged}, SnapshotPageUpdate{4, last}};
    const auto reject = [&](std::span<const SnapshotPageUpdate> batch, std::uint64_t generation,
                            ErrorCode code) {
        const auto result = file->commit_page_images(batch, generation);
        const auto layout = take(file->layout());
        require(!result && result.error().code == code && layout.generation == 1 &&
                    layout.payload_bytes == original.size() && take(file->read()).payload == original &&
                    read_file(path) == prior && read_file(wal_path(path)).empty(),
                "rejected images preserve the cache and both files");
    };
    reject(updates, 3, ErrorCode::conflict);
    reject({}, 2, ErrorCode::invalid_argument);
    const std::array duplicate{updates[0], updates[0]};
    reject(duplicate, 2, ErrorCode::invalid_argument);
    const std::array unordered{updates[1], updates[0]};
    reject(unordered, 2, ErrorCode::invalid_argument);
    const std::array bad_id{updates[0], SnapshotPageUpdate{5, last}};
    reject(bad_id, 2, ErrorCode::invalid_argument);
    const std::array bad_size{SnapshotPageUpdate{0, std::span(first).first(kPageBytes - 1)}};
    reject(bad_size, 2, ErrorCode::invalid_argument);
    last.back() = std::byte{1};
    reject(updates, 2, ErrorCode::invalid_argument);
    last.back() = std::byte{0};

    auto target = original;
    for (const auto& update : updates) {
        const auto offset = update.index * kPageBytes;
        std::ranges::copy(update.bytes.first(std::min<std::size_t>(kPageBytes, target.size() - offset)),
                          std::span(target).subspan(offset).begin());
    }
    const auto verify = [&](std::uint64_t generation) {
        success(reference->commit_owned(Snapshot{generation, target}));
        const auto raw = read_file(path);
        const auto observed = take(file->read());
        require(load(raw, 40, 4) == checksum(target) && raw == read_file(reference_path) &&
                    observed.generation == generation && observed.payload == target &&
                    read_file(wal_path(path)).empty(),
                "sparse page checkpoint and checksum equal the complete encoder");
    };

    success(file->commit_page_images(updates, 2));
    verify(2);
    rejected_read(0, 1, destination, ErrorCode::conflict);
    success(file->commit_page_images(updates, 3));
    verify(3);
    file.reset();
    file = take(SnapshotFile::open(path));
    require(take(file->layout()).generation == 3 && take(file->read()).payload == target,
            "same-extent result reopens through the existing legacy recovery authority");
}

/// Checks committed WAL repairs an old-CRC-invalid, unaligned partial main before root validation.
void reconstruct_before_replay_and_old_crc(const Scratch& scratch) {
    const auto path = scratch.path("partial-main-replay");
    std::vector<std::byte> old_payload(2 * kPageBytes, std::byte{0x42});
    {
        auto database = take(SnapshotFile::open(path));
        success(database->commit(old_payload, 1));
    }
    auto raw = read_file(path);
    auto target = old_payload;
    target[3] = std::byte{0x99};
    target.resize(2 * kPageBytes + 111, std::byte{0x23});
    const auto wal = select_frames(make_wal(raw, 2, target), {0, 2});
    // Model an in-place prefix on an existing page and an extending prefix on a new page.
    raw[2 * kPageBytes + 3] = target[3];
    raw.resize(4 * kPageBytes + 7, std::byte{0x23});
    write_file(path, raw);
    write_file(wal_path(path), wal);
    auto database = take(SnapshotFile::open(path));
    require(take(database->read()).payload == target && take(database->read()).generation == 2,
            "committed WAL repairs an old-CRC-invalid, unaligned partial main before root validation");
    require(std::filesystem::file_size(path) == 5 * kPageBytes,
            "replay completes the extending full logical page");
    database.reset();

    // Synthesize the new root becoming visible ahead of some data in the shared main sync.
    const auto target_main = read_file(path);
    std::copy_n(target_main.begin(), kPageBytes, raw.begin());
    write_file(path, raw);
    write_file(wal_path(path), wal);
    database = take(SnapshotFile::open(path));
    require(take(database->read()).payload == target && take(database->read()).generation == 2 &&
                read_file(path) == target_main,
            "one visible target root and partial data replay the exact synchronized WAL target");
    database.reset();

    write_file(wal_path(path), wal);
    database = take(SnapshotFile::open(path));
    require(take(database->read()).payload == target && std::filesystem::file_size(wal_path(path)) == 0,
            "same-target descriptor replays sparse frames idempotently");
}

/// Checks base gaps around both frames reconstruct the exact payload with a partial final page.
void reconstruct_unframed_runs_and_partial_padding(const Scratch& scratch) {
    const auto path = scratch.path("unframed-runs");
    std::vector<std::byte> base(7 * kPageBytes + 37);
    for (std::size_t index = 0; index < base.size(); ++index) {
        base[index] = static_cast<std::byte>((index / 73) % 251);
    }
    {
        auto database = take(SnapshotFile::open(path));
        success(database->commit(base, 1));
    }
    const auto checkpoint = read_file(path);
    auto target = base;
    target[2 * kPageBytes + 3] ^= std::byte{1};
    target[5 * kPageBytes + 11] ^= std::byte{1};
    const auto archive = select_frames(make_wal(checkpoint, 2, target), {2, 5});

    auto damaged = checkpoint;
    damaged.back() = std::byte{1};
    write_file(path, damaged);
    write_file(wal_path(path), archive);
    const auto rejected = SnapshotFile::open(path);
    require(!rejected && rejected.error().code == ErrorCode::corruption && read_file(path) == damaged &&
                read_file(wal_path(path)) == archive,
            "invalid unframed final padding is rejected before replay");

    write_file(path, checkpoint);
    auto database = take(SnapshotFile::open(path));
    const auto recovered = take(database->read());
    require(recovered.payload == target && recovered.generation == 2 && read_file(wal_path(path)).empty(),
            "base gaps around both frames reconstruct the exact payload with a partial final page");
    const auto result = read_file(path);
    const auto logical = std::span{result}.subspan(2 * kPageBytes, target.size());
    require(std::ranges::equal(logical, target) &&
                std::ranges::all_of(std::span{result}.subspan(2 * kPageBytes + target.size()),
                                    [](auto byte) { return byte == std::byte{}; }),
            "replayed logical bytes and full final padding remain canonical");

    SnapshotPatch patch{kPageBytes - 3, {}, {}};
    const auto position = std::span{target}.subspan(patch.offset, patch.before.size());
    std::ranges::copy(position, patch.before.begin());
    std::ranges::transform(patch.before, patch.after.begin(), [](auto byte) { return byte ^ std::byte{1}; });
    success(database->commit_fixed(std::span{&patch, 1}, 3));
    std::ranges::copy(patch.after, position.begin());
    const auto modified = take(database->read());
    require(modified.generation == 3 && modified.payload == target && recovered.payload != target,
            "sparse mutation edits the recovered cache independently of earlier owning reads");

    success(database->commit_owned(Snapshot{4, base}));
    const auto replaced = take(database->read());
    require(replaced.generation == 4 && replaced.payload == base && read_file(wal_path(path)).empty(),
            "the next full commit replaces the recovered cache with its owned payload");
}

/// Checks that complete WAL validation precedes all replay mutation and preserves evidence.
void invalid_sparse_wal_never_mutates_main(const Scratch& scratch) {
    const auto path = scratch.path("sparse-wal-validation");
    std::vector<std::byte> base(3 * kPageBytes, std::byte{0x45});
    {
        auto database = take(SnapshotFile::open(path));
        success(database->commit(base, 1));
    }
    const auto baseline = read_file(path);
    auto target = base;
    target[1] = std::byte{0x89};
    target.resize(target.size() - 3);
    const auto original = make_wal(baseline, 2, target);
    for (unsigned variant = 0; variant != 8; ++variant) {
        auto wal = original;
        switch (variant) {
        case 0:
            store(wal, kWalHeaderBytes + kFrameBytes, 0);
            reseal_frame(wal, 1);
            break;
        case 1:
            store(wal, kWalHeaderBytes, 3);
            reseal_frame(wal, 0);
            break;
        case 2:
            store(wal, kWalHeaderBytes + 12, 1, 4);
            reseal_frame(wal, 0);
            break;
        case 3:
            wal[kWalHeaderBytes + 16] ^= std::byte{1};
            break;
        case 4:
            wal[kWalHeaderBytes + 3 * kFrameBytes - 1] = std::byte{1};
            reseal_frame(wal, 2);
            break;
        case 5:
            store(wal, 52, load(wal, 52, 4) ^ 1U, 4);
            reseal_wal(wal);
            break;
        case 6:
            store(wal, 32, base.size() + 1);
            reseal_wal(wal);
            break;
        case 7: {
            auto footer = std::span{wal}.last(32);
            store(footer, 24, load(wal, 80, 4) ^ 1U, 4);
            store(footer, 28, 0, 4);
            store(footer, 28, checksum(footer), 4);
            break;
        }
        }
        write_file(path, baseline);
        write_file(wal_path(path), wal);
        const auto result = SnapshotFile::open(path);
        require(!result && result.error().code == ErrorCode::corruption,
                "complete malformed frame/descriptor/footer rejects");
        require(read_file(path) == baseline && read_file(wal_path(path)) == wal,
                "complete WAL validation precedes all replay mutation and preserves evidence");
    }
    auto damaged = baseline;
    damaged[3 * kPageBytes + 5] ^= std::byte{1};
    const auto sparse = select_frames(make_wal(baseline, 2, base), {0});
    write_file(path, damaged);
    write_file(wal_path(path), sparse);
    auto result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption && read_file(path) == damaged,
            "unframed corruption fails complete target CRC before replay");

    auto partial_tail = baseline;
    partial_tail.push_back(std::byte{});
    const auto unrepairable = make_wal(baseline, 2, base);
    write_file(path, partial_tail);
    write_file(wal_path(path), unrepairable);
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption && read_file(path) == partial_tail &&
                read_file(wal_path(path)) == unrepairable,
            "unaligned tail beyond all redo frames rejects before mutation rather than failing next reopen");

    auto one_page = baseline;
    for (std::size_t slot = 0; slot != 2; ++slot) {
        auto header = std::span{one_page}.subspan(slot * kPageBytes, kPageBytes);
        store(header, 32, kPageBytes);
        store(header, 40, checksum(std::span{base}.first(kPageBytes)), 4);
        store(header, 44, 0, 4);
        store(header, 44, checksum(header), 4);
    }
    std::vector<std::byte> zero_growth(2 * kPageBytes);
    std::copy_n(base.begin(), kPageBytes, zero_growth.begin());
    const auto missing_new = select_frames(make_wal(one_page, 2, zero_growth), {0});
    write_file(path, one_page);
    write_file(wal_path(path), missing_new);
    result = SnapshotFile::open(path);
    require(!result && result.error().code == ErrorCode::corruption && read_file(path) == one_page,
            "every newly logical page requires an explicit frame even when zero-filled");
}

/// Checks that root rejection preserves both files exactly.
void current_root_admission_preserves_user_files(const Scratch& scratch) {
    const auto path = scratch.path("current-root-admission");
    const auto payload = bytes("preserve database bytes");
    {
        auto database = take(SnapshotFile::open(path));
        success(database->commit(payload, 1));
    }
    auto main = read_file(path);
    auto first_root = std::span{main}.first(kPageBytes);
    const auto magic = bytes("GLIFR001");
    std::copy(magic.begin(), magic.end(), first_root.begin());
    store(first_root, 8, 1, 4);
    store(first_root, 44, 0, 4);
    store(first_root, 44, checksum(first_root), 4);
    write_file(path, main);
    {
        auto database = take(SnapshotFile::open(path));
        const auto snapshot = take(database->read());
        require(snapshot.generation == 1 && snapshot.payload == payload,
                "a valid current root can recover with a foreign peer");
    }

    std::copy(first_root.begin(), first_root.end(), main.begin() + kPageBytes);
    const auto wal = bytes("preserve opaque WAL bytes");
    write_file(path, main);
    write_file(wal_path(path), wal);
    const auto rejected = SnapshotFile::open(path);
    require(!rejected && rejected.error().code == ErrorCode::corruption,
            "a database without a valid current root is rejected");
    require(read_file(path) == main && read_file(wal_path(path)) == wal,
            "root rejection preserves both files exactly");
    std::filesystem::remove(wal_path(path));
    const auto absent_wal = SnapshotFile::open(path);
    require(!absent_wal && absent_wal.error().code == ErrorCode::corruption &&
                !std::filesystem::exists(wal_path(path)) && read_file(path) == main,
            "root rejection does not create an absent WAL");
}

} // namespace

/// Runs checked snapshot, WAL recovery and file ownership cases.
int main() {
    try {
        const Scratch scratch;
        round_trip_and_exclusive_lock(scratch);
        redundant_superblock_and_payload_corruption(scratch);
        complete_wal_recovery_and_idempotence(scratch);
        complete_wal_recovery_checks_all_batches(scratch);
        incomplete_wal_is_uncommitted(scratch);
        damaged_complete_wal_fails_closed(scratch);
        foreign_or_divergent_wal_fails_closed(scratch);
        malformed_main_files_and_limits(scratch);
        generation_overflow_is_rejected(scratch);
        checksum_valid_extent_boundaries(scratch);
        checksum_valid_wal_extent_boundaries(scratch);
        incremental_pages_and_retained_tail(scratch);
        owned_commit_preserves_input_and_canonical_padding(scratch);
        borrowed_same_extent_cache(scratch);
        full_snapshot_sparse_checksum(scratch);
        fixed_commit_matches_full_payload(scratch);
        page_images_match_full_payload(scratch);
        reconstruct_before_replay_and_old_crc(scratch);
        reconstruct_unframed_runs_and_partial_padding(scratch);
        invalid_sparse_wal_never_mutates_main(scratch);
        current_root_admission_preserves_user_files(scratch);
        std::cout << "storage tests passed\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "storage tests failed: " << exception.what() << '\n';
        return 1;
    }
}
