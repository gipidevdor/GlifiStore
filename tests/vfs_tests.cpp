// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "platform/target.hpp"
#include "scratch_directory.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <type_traits>
#include <utility>

namespace {

using glifistore::ErrorCode;
using glifistore::vfs::detail::NativeFile;
namespace platform = glifistore::platform;

static_assert(!std::is_copy_constructible_v<NativeFile> && !std::is_copy_assignable_v<NativeFile>);
static_assert(!std::is_move_constructible_v<NativeFile> && !std::is_move_assignable_v<NativeFile>);
static_assert(!std::is_polymorphic_v<NativeFile> && std::is_nothrow_destructible_v<NativeFile>);
static_assert(!std::is_copy_constructible_v<platform::NativeFileBackend> &&
              !std::is_move_constructible_v<platform::NativeFileBackend>);
#ifndef GLIFISTORE_VFS_FAULT_TESTING
static_assert(sizeof(NativeFile) == sizeof(platform::NativeFileBackend));
static_assert(alignof(NativeFile) == alignof(platform::NativeFileBackend));
#endif
static_assert(platform::kOperatingSystem == platform::OperatingSystem::macos);
static_assert(platform::kBackendFamily == platform::BackendFamily::darwin);
static_assert(platform::kFileSync == platform::SyncPrimitive::full_fsync);
static_assert(platform::kDirectorySync == platform::DirectorySync::fsync);
static_assert(platform::kOffsetIo == platform::OffsetIo::positional);

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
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

using Scratch = glifistore::test::ScratchDirectory;

/// Checks that one fixture removes only its own child under a shared parent.
void scratch_scopes_are_independent(const Scratch& retained) {
    const auto marker = retained.path() / "owned.dat";
    NativeFile retained_file;
    require(take(retained_file.open(marker)), "create marker in retained scratch root");
    std::filesystem::path removed_path;
    {
        const Scratch removed;
        removed_path = removed.path();
        require(removed_path != retained.path() &&
                    removed_path.parent_path() == retained.path().parent_path(),
                "fixtures acquire distinct roots under the same test parent");
        NativeFile temporary_file;
        require(take(temporary_file.open(removed_path / "temporary.dat")), "create temporary fixture file");
    }
    require(!std::filesystem::exists(removed_path) && std::filesystem::is_regular_file(marker),
            "one fixture removes its root and preserves the other owner's file");
}

/// Checks that a second owner cannot acquire the nonblocking exclusive lock.
void exclusive_ownership(const std::filesystem::path& path) {
    {
        NativeFile owner;
        require(take(owner.open(path)), "first open creates the native file");
        success(owner.lock());
        require(take(owner.size()) == 0, "new file is empty");
        {
            NativeFile contender;
            require(!take(contender.open(path)), "second native handle observes the existing file");
            const auto locked = contender.lock();
            require(!locked && locked.error().code == ErrorCode::busy,
                    "a second owner cannot acquire the nonblocking exclusive lock");
        }
    }
    NativeFile reopened;
    require(!take(reopened.open(path)), "released native file can be reopened");
    success(reopened.lock());
}

/// Checks empty transfers do not extend the file.
void transfers_and_resize(const std::filesystem::path& path) {
    NativeFile file;
    require(take(file.open(path)), "create transfer fixture");
    success(file.lock());
    std::array<std::byte, 257> written{};
    for (std::size_t index = 0; index < written.size(); ++index) {
        written[index] = static_cast<std::byte>((index * 19 + 7) % 251);
    }
    constexpr std::uint64_t offset = 37;
    success(file.write(offset, written));
    require(take(file.size()) == offset + written.size(), "nonzero-offset write extends to its endpoint");
    std::array<std::byte, written.size()> restored{};
    success(file.read(offset, restored));
    require(restored == written, "exact byte roundtrip at a nonzero offset");

    std::array<std::byte, 1> eof{};
    const auto failed = file.read(offset + written.size(), eof);
    require(!failed && failed.error().code == ErrorCode::corruption,
            "EOF is a checked incomplete-read error");
    std::array<std::byte, 16> crossing{};
    crossing.fill(std::byte{0xcc});
    const auto partial = file.read(offset + written.size() - 8, crossing);
    require(!partial && partial.error().code == ErrorCode::corruption,
            "a request crossing EOF cannot be reported as a complete read");
    require(std::equal(written.end() - 8, written.end(), crossing.begin()) &&
                std::all_of(crossing.begin() + 8, crossing.end(),
                            [](auto byte) { return byte == std::byte{0xcc}; }),
            "an incomplete read may expose its transferred prefix but preserves the untouched tail");

    success(file.resize(13));
    require(take(file.size()) == 13, "resize truncates to the requested length");
    success(file.resize(0));
    success(file.write(4096, std::span<const std::byte>{}));
    success(file.read(4096, std::span<std::byte>{}));
    require(take(file.size()) == 0, "empty transfers do not extend the file");
    success(file.resize(512));
    require(take(file.size()) == 512, "resize extends to the requested length");
    success(file.write(101, written));
    success(file.read(101, restored));
    require(restored == written && take(file.size()) == 512,
            "an in-range positional request does not change the file extent");
    success(file.sync());
    success(glifistore::vfs::detail::sync_parent(path));
    // These calls establish observed native return values, not physical durability.
}

/// Verify borrowed slices concatenate at the admitted offset and reject invalid shape or range.
void positional_write_slices(const std::filesystem::path& path) {
    constexpr std::array prefix{std::byte{1}, std::byte{2}};
    constexpr std::array body{std::byte{3}, std::byte{4}, std::byte{5}};
    constexpr std::array tail{std::byte{6}};
    const std::array<std::span<const std::byte>, 3> slices{prefix, body, tail};
    NativeFile file;
    const auto closed = file.write_slices(0, {});
    require(!closed && closed.error().code == ErrorCode::closed,
            "owner admission precedes vector shape validation");
    require(take(file.open(path)), "create positional slice fixture");
    success(file.lock());
    success(file.write_slices(3, slices));
    constexpr std::array expected{std::byte{},  std::byte{},  std::byte{},  std::byte{1}, std::byte{2},
                                  std::byte{3}, std::byte{4}, std::byte{5}, std::byte{6}};
    auto actual = expected;
    actual.fill(std::byte{0xff});
    const std::array<std::span<const std::byte>, 2> invalid{prefix, {}};
    const auto empty = file.write_slices(0, {});
    const auto empty_part = file.write_slices(0, invalid);
    std::array<std::span<const std::byte>, NativeFile::kMaxWriteSlices + 1> excessive;
    excessive.fill(tail);
    const auto too_many = file.write_slices(0, excessive);
    const auto overflow = file.write_slices(platform::NativeFileBackend::maximum_offset() - 3, slices);
    require(!empty && empty.error().code == ErrorCode::invalid_argument && !empty_part &&
                empty_part.error().code == ErrorCode::invalid_argument && !too_many &&
                too_many.error().code == ErrorCode::invalid_argument && !overflow &&
                overflow.error().code == ErrorCode::limit,
            "invalid vectors reject before file effects");
    success(file.read(0, actual));
    require(actual == expected && take(file.size()) == expected.size(),
            "slice order, prefix and exact file extent survive rejected requests");
}

/// Requires the native I/O error when opening below a missing parent directory.
void failed_open(const std::filesystem::path& root) {
    NativeFile file;
    const auto opened = file.open(root / "missing-parent" / "file.dat");
    require(!opened && opened.error().code == ErrorCode::io, "missing parent returns the native I/O class");
    const auto synced = glifistore::vfs::detail::sync_parent(root / "missing-parent" / "file.dat");
    require(!synced && synced.error().code == ErrorCode::io, "missing directory cannot report sync success");
}

/// Keeps admission and incomplete-read outcomes when diagnostic storage is exhausted.
void exhausted_native_diagnostics(const std::filesystem::path& path) {
    const auto under_exhaustion = [](const auto& operation) {
        const glifistore::test::AllocationFailure exhausted;
        return operation();
    };
    NativeFile file;
    constexpr std::array bytes{std::byte{0x2a}};
    constexpr std::array canary{std::byte{0x19}, std::byte{0x19}};
    auto output = canary;
    const auto closed = under_exhaustion([&] { return file.read(0, output); });
    require(!closed && closed.error().code == ErrorCode::closed && closed.error().message.empty() &&
                output == canary,
            "exhausted closed diagnostic preserves the destination and checked class");

    require(take(file.open(path)), "create diagnostic exhaustion fixture");
    success(file.write(0, bytes));
    constexpr auto maximum = platform::NativeFileBackend::maximum_offset();
    const auto limited = under_exhaustion([&] { return file.read(maximum, output); });
    require(!limited && limited.error().code == ErrorCode::limit && limited.error().message.empty() &&
                output == canary,
            "exhausted range diagnostic preserves the destination and checked class");

    const auto truncated = under_exhaustion([&] { return file.read(0, output); });
    require(!truncated && truncated.error().code == ErrorCode::corruption &&
                truncated.error().message.empty() && output[0] == bytes[0] && output[1] == canary[1],
            "exhausted EOF diagnostic preserves the transferred prefix and checked class");
    require(take(file.size()) == bytes.size(), "diagnostic exhaustion preserves the open file owner");
}

/// Checks that repeated open preserves the original owner instead of replacing its handle.
void admission_and_owner_preservation(const std::filesystem::path& root) {
    std::array<std::byte, 2> canary{std::byte{0xa1}, std::byte{0xb2}};
    const auto unchanged = canary;
    NativeFile unopened;
    const auto no_size = unopened.size();
    const auto no_lock = unopened.lock();
    const auto no_read = unopened.read(0, canary);
    const auto no_write = unopened.write(0, canary);
    const auto no_resize = unopened.resize(0);
    const auto no_sync = unopened.sync();
    require(!no_size && no_size.error().code == ErrorCode::closed && !no_lock &&
                no_lock.error().code == ErrorCode::closed && !no_read &&
                no_read.error().code == ErrorCode::closed && !no_write &&
                no_write.error().code == ErrorCode::closed && !no_resize &&
                no_resize.error().code == ErrorCode::closed && !no_sync &&
                no_sync.error().code == ErrorCode::closed && canary == unchanged,
            "unopened operations reject before native effects or buffer changes");

    const auto empty = unopened.open({});
    require(!empty && empty.error().code == ErrorCode::invalid_argument,
            "empty native path is rejected before acquisition");
    const auto prefix = root / "nul-prefix.dat";
    auto native = prefix.native();
    native.push_back(std::filesystem::path::value_type{});
    native += std::filesystem::path{"ignored-suffix"}.native();
    const std::filesystem::path ambiguous{native};
    const auto nul = unopened.open(ambiguous);
    const auto nul_parent = glifistore::vfs::detail::sync_parent(ambiguous);
    require(!nul && nul.error().code == ErrorCode::invalid_argument && !std::filesystem::exists(prefix) &&
                !nul_parent && nul_parent.error().code == ErrorCode::invalid_argument,
            "embedded NUL cannot create or synchronize the OS-visible path prefix");

    const auto owned_path = root / "admission.dat";
    const auto other_path = root / "must-not-open.dat";
    {
        NativeFile owner;
        require(take(owner.open(owned_path)), "create admission fixture");
        success(owner.lock());
        success(owner.write(0, unchanged));
        const auto repeated = owner.open(other_path);
        require(!repeated && repeated.error().code == ErrorCode::invalid_argument &&
                    !std::filesystem::exists(other_path),
                "repeated open preserves the original owner instead of replacing its handle");
        NativeFile contender;
        require(!take(contender.open(owned_path)), "original file remains available for lock contention");
        const auto denied = contender.lock();
        require(!denied && denied.error().code == ErrorCode::busy,
                "rejected repeated open preserves the original exclusive lock");

        constexpr auto maximum = platform::NativeFileBackend::maximum_offset();
        success(owner.read(maximum, std::span<std::byte>{}));
        success(owner.write(maximum, std::span<const std::byte>{}));
        const auto read_past_limit = owner.read(maximum, canary);
        const auto write_past_limit = owner.write(maximum, unchanged);
        const auto overflowing_read = owner.read(std::numeric_limits<std::uint64_t>::max(), canary);
        require(!read_past_limit && read_past_limit.error().code == ErrorCode::limit && !write_past_limit &&
                    write_past_limit.error().code == ErrorCode::limit && !overflowing_read &&
                    overflowing_read.error().code == ErrorCode::limit && canary == unchanged &&
                    take(owner.size()) == unchanged.size(),
                "extreme ranges reject without touching buffers, stored bytes or file extent");
        if constexpr (maximum != std::numeric_limits<std::uint64_t>::max()) {
            const auto beyond = owner.read(maximum + 1, std::span<std::byte>{});
            const auto huge_resize = owner.resize(maximum + 1);
            require(!beyond && beyond.error().code == ErrorCode::limit,
                    "even an empty transfer requires a representable native offset");
            require(!huge_resize && huge_resize.error().code == ErrorCode::limit &&
                        take(owner.size()) == unchanged.size(),
                    "overlarge resize is rejected before creating a huge file");
        }
        canary.fill(std::byte{});
        success(owner.read(0, canary));
        require(canary == unchanged, "rejected range and repeated-open operations preserve original bytes");
    }
    NativeFile released;
    require(!take(released.open(owned_path)), "original file reopens after owner destruction");
    success(released.lock());
}

/// Checks descriptor kind rejection, retry and the two final-symlink policies.
void existing_regular_file_admission(const std::filesystem::path& root) {
    const auto fifo = root / "existing-fifo";
    const auto regular = root / "existing-regular.dat";
    const auto missing = root / "existing-missing.dat";
    const auto alias = root / "existing-regular-link";
    constexpr std::array marker{std::byte{0x19}, std::byte{0xbe}};
    require(::mkfifo(fifo.c_str(), 0600) == 0, "create a private FIFO fixture");
    {
        NativeFile writer;
        require(take(writer.open(regular)), "create a regular admission fixture");
        success(writer.lock());
        success(writer.write(0, marker));
    }

    for (const bool existing_only : std::array{false, true}) {
        NativeFile owner;
        const auto rejected = existing_only ? owner.open_existing(fifo) : owner.open(fifo);
        const auto closed = owner.size();
        require(!rejected && rejected.error().code == ErrorCode::invalid_argument && !closed &&
                    closed.error().code == ErrorCode::closed,
                "a nonregular descriptor is rejected without adopting ownership");
        require(!take(owner.open_existing(missing)) && !std::filesystem::exists(missing),
                "missing existing-only path stays absent after the failed acquisition");
        const auto retry = existing_only ? owner.open_existing(regular) : owner.open(regular);
        require(take(retry) == existing_only, "the same owner retries with existing-file classification");
        success(owner.lock());
        std::array<std::byte, marker.size()> actual{};
        success(owner.read(0, actual));
        require(actual == marker && take(owner.size()) == marker.size(),
                "admitted existing regular descriptor retains normal positional I/O");
    }
    require(std::filesystem::is_fifo(std::filesystem::symlink_status(fifo)),
            "rejection leaves the FIFO fixture in place");

    std::filesystem::create_symlink(regular.filename(), alias);
    NativeFile linked;
    const auto rejected_link = linked.open_existing(alias);
    require(!rejected_link && rejected_link.error().code == ErrorCode::io,
            "existing-only acquisition still rejects a final symlink");
    require(!take(linked.open(alias)) && take(linked.size()) == marker.size(),
            "open-or-create still accepts a symlink resolving to a regular file");
}

#ifdef GLIFISTORE_VFS_FAULT_TESTING
/// Checks that known closed requests reject before an armed fault observer.
void instrumented_admission(const std::filesystem::path& root) {
    namespace fault = glifistore::vfs::detail::testing;

    struct Trace {
        const std::filesystem::path& expected;
        std::size_t events = 0;
        bool correct_path = true;
        fault::Effect effect = fault::Effect::fail_io;

        /// Counts fault events and returns the fixture’s configured write prefix.
        static fault::Decision observe(void* context, const fault::Event& event) noexcept {
            auto& self = *static_cast<Trace*>(context);
            ++self.events;
            self.correct_path = self.correct_path && event.path.native() == self.expected.native();
            return {self.effect, 0};
        }
    };

    const auto path = root / "observed-owner.dat";
    Trace trace{path};
    fault::Observer observer{&trace, &Trace::observe};
    const fault::ObserverScope scope{observer};
    const std::array<std::byte, 1> byte{std::byte{0x7a}};
    NativeFile unopened;
    const auto closed_write = unopened.write(0, byte);
    const auto closed_resize = unopened.resize(0);
    const auto closed_sync = unopened.sync();
    require(!closed_write && closed_write.error().code == ErrorCode::closed && !closed_resize &&
                closed_resize.error().code == ErrorCode::closed && !closed_sync &&
                closed_sync.error().code == ErrorCode::closed && trace.events == 0,
            "known closed requests reject before an armed fault observer");

    NativeFile owner;
    require(take(owner.open(path)), "create observed owner");
    success(owner.lock());
    const auto rejected = owner.open(root / "wrong-observer-path.dat");
    require(!rejected && rejected.error().code == ErrorCode::invalid_argument,
            "observed owner rejects a replacement path");

    trace.effect = fault::Effect::write_prefix;
    constexpr auto maximum = platform::NativeFileBackend::maximum_offset();
    const auto invalid_write = owner.write(maximum, byte);
    require(!invalid_write && invalid_write.error().code == ErrorCode::limit && trace.events == 0 &&
                take(owner.size()) == 0,
            "prefix-zero injection cannot bypass original full-span range admission");
    if constexpr (maximum != std::numeric_limits<std::uint64_t>::max()) {
        const auto invalid_empty = owner.write(maximum + 1, std::span<const std::byte>{});
        const auto invalid_resize = owner.resize(maximum + 1);
        require(!invalid_empty && invalid_empty.error().code == ErrorCode::limit && !invalid_resize &&
                    invalid_resize.error().code == ErrorCode::limit && trace.events == 0,
                "unrepresentable requests do not reach the armed observer");
    }
    trace.effect = fault::Effect::proceed;
    success(owner.write(0, byte));
    require(trace.events == 2 && trace.correct_path && take(owner.size()) == byte.size(),
            "admitted writes retain before/after events and the original owner path");
}
#endif

} // namespace

/// Runs native file admission, ownership and positional I/O witnesses.
int main() {
    try {
        const Scratch scratch;
        scratch_scopes_are_independent(scratch);
        exclusive_ownership(scratch.path() / "ownership.dat");
        transfers_and_resize(scratch.path() / "transfers.dat");
        positional_write_slices(scratch.path() / "vector.dat");
        failed_open(scratch.path());
        exhausted_native_diagnostics(scratch.path() / "diagnostic-exhaustion.dat");
        admission_and_owner_preservation(scratch.path());
        existing_regular_file_admission(scratch.path());
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        instrumented_admission(scratch.path());
#endif
        std::cout << "Native VFS contract passed: target=" << platform::kOperatingSystemName
                  << ", backend=" << platform::kBackendFamilyName
                  << "; syscall results only, no physical durability qualification\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
