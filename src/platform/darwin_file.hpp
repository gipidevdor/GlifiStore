// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "platform/io_admission.hpp"
#include "platform/target.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <filesystem>
#include <limits>
#include <span>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <type_traits>
#include <unistd.h>
#include <utility>

namespace glifistore::platform::detail {

class DarwinFile {
  public:
    static constexpr std::size_t kMaxWriteSlices = 64;
    static_assert(kMaxWriteSlices <= IOV_MAX);
    static constexpr auto kPrivateScratchName = "payload";

    DarwinFile() = default;

    /// Close the descriptor if acquisition completed before destruction.
    ~DarwinFile() {
        close_owned();
    }

    DarwinFile(const DarwinFile&) = delete;
    DarwinFile& operator=(const DarwinFile&) = delete;
    DarwinFile(DarwinFile&&) = delete;
    DarwinFile& operator=(DarwinFile&&) = delete;

    /// Use the positive off_t range to bound on-disk positions.
    [[nodiscard]] static constexpr std::uint64_t maximum_offset() noexcept {
        return native_offset_limit<off_t>();
    }

    /// Treat a nonnegative descriptor as the ownership witness.
    [[nodiscard]] bool is_open() const noexcept {
        return descriptor_ >= 0;
    }

    /// Check both single-descriptor ownership and native path admissibility.
    [[nodiscard]] Result<void> admit_open(const std::filesystem::path& path) const {
        return admit_native_open(is_open(), path);
    }

    /// Reject operations whose descriptor has never been acquired.
    [[nodiscard]] Result<void> admit_owned() const {
        if (!is_open()) {
            return failure_with_optional_text(ErrorCode::closed, "native file is not open");
        }
        return {};
    }

    /// Check ownership and the representable end position before native I/O.
    [[nodiscard]] Result<void> admit_transfer(std::uint64_t offset, std::size_t bytes) const {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        return admit_native_range<off_t>(offset, bytes);
    }

    /// Validate every borrowed slice and the aggregate positional transfer.
    [[nodiscard]] Result<std::size_t>
    admit_write_slices(std::uint64_t offset, std::span<const std::span<const std::byte>> slices) const {
        if (auto owned = admit_owned(); !owned) {
            return std::unexpected(std::move(owned.error()));
        }
        if (slices.empty() || slices.size() > kMaxWriteSlices) {
            return failure_with_optional_text(ErrorCode::invalid_argument,
                                              "invalid positional write slice count");
        }
        constexpr auto kMaxTransfer = static_cast<std::size_t>(std::numeric_limits<ssize_t>::max());
        std::size_t total = 0;
        for (const auto slice : slices) {
            if (slice.empty()) {
                return failure_with_optional_text(ErrorCode::invalid_argument,
                                                  "empty positional write slice");
            }
            if (slice.size() > kMaxTransfer - total) {
                return failure_with_optional_text(ErrorCode::limit,
                                                  "positional write exceeds native transfer limit");
            }
            total += slice.size();
        }
        if (auto range = admit_native_range<off_t>(offset, total); !range) {
            return std::unexpected(std::move(range.error()));
        }
        return total;
    }

    /// Reject a requested extent that cannot be passed to ftruncate.
    [[nodiscard]] Result<void> admit_resize(std::uint64_t bytes) const {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        if (bytes > maximum_offset()) {
            return failure_with_optional_text(ErrorCode::limit,
                                              "native file size exceeds representable extent");
        }
        return {};
    }

    /// Attempt exclusive creation first and open an existing path only on EEXIST.
    [[nodiscard]] Result<bool> open(const std::filesystem::path& path) {
        if (auto admitted = admit_open(path); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        descriptor_ = ::open(path.c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (descriptor_ >= 0) {
            return true;
        }
        const int create_error = errno;
        if (create_error != EEXIST) {
            return native_io_failure("create database file", create_error);
        }
        if (auto opened = acquire_existing(path, ExistingMode::follow); !opened) {
            return std::unexpected(std::move(opened.error()));
        }
        return false;
    }

    /// Open without following the last symlink and distinguish absence from failure.
    [[nodiscard]] Result<bool> open_existing(const std::filesystem::path& path) {
        if (auto admitted = admit_open(path); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        return acquire_existing(path, ExistingMode::no_follow);
    }

    /// Create an unnamed scratch descriptor inside a newly owned private directory.
    [[nodiscard]] Result<void> open_unlinked_scratch(const std::filesystem::path& directory) {
        if (auto admitted = admit_open(directory); !admitted) {
            return admitted;
        }
        DarwinFile parent;
        parent.descriptor_ = ::open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (!parent.is_open()) {
            const int native_code = errno;
            return native_io_failure("open private scratch directory", native_code);
        }
        DarwinFile candidate;
        candidate.descriptor_ = ::openat(parent.descriptor_, kPrivateScratchName,
                                         O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
        if (!candidate.is_open()) {
            const int native_code = errno;
            return native_io_failure("create private scratch file", native_code);
        }
        while (::unlinkat(parent.descriptor_, kPrivateScratchName, 0) != 0) {
            const int native_code = errno;
            if (native_code != EINTR) {
                return native_io_failure("unlink private scratch file", native_code);
            }
        }
        descriptor_ = std::exchange(candidate.descriptor_, -1);
        return {};
    }

    /// Acquire a nonblocking exclusive lock and map contention to busy.
    [[nodiscard]] Result<void> lock() {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        if (::flock(descriptor_, LOCK_EX | LOCK_NB) != 0) {
            const int native_code = errno;
            if (native_code == EWOULDBLOCK) {
                return failure_with_optional_text(ErrorCode::busy, "database is already open");
            }
            return native_io_failure("lock database", native_code);
        }
        return {};
    }

    /// Read the current descriptor extent and reject a negative size.
    [[nodiscard]] Result<std::uint64_t> size() const {
        if (auto admitted = admit_owned(); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        struct stat status{};
        if (::fstat(descriptor_, &status) != 0) {
            const int native_code = errno;
            return native_io_failure("size database file", native_code);
        }
        if (status.st_size < 0) {
            return failure_with_optional_text(ErrorCode::corruption, "negative database file size");
        }
        return static_cast<std::uint64_t>(status.st_size);
    }

    /// Loop over bounded positional reads and distinguish an interrupted call from early EOF.
    [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> bytes) const {
        return transfer<ContiguousOperation::read>(offset, bytes);
    }

    /// Loop over bounded positional writes and require each successful call to advance.
    [[nodiscard]] Result<void> write(std::uint64_t offset, std::span<const std::byte> bytes) {
        return transfer<ContiguousOperation::write>(offset, bytes);
    }

    /// Write an admitted vector or its shortened fault prefix without copying any data.
    [[nodiscard]] Result<void> write_admitted_slices(std::uint64_t offset,
                                                     std::span<const std::span<const std::byte>> slices,
                                                     std::size_t bytes) {
        if (bytes == 0) {
            return {};
        }
        if (__builtin_available(macOS 11.0, *)) {
            std::array<iovec, kMaxWriteSlices> vectors;
            std::size_t count = 0;
            auto unlisted = bytes;
            for (const auto slice : slices) {
                const auto size = std::min(slice.size(), unlisted);
                // ES.50 interoperability exception. pwritev reads the buffer through the C iovec void*.
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
                vectors[count++] = {const_cast<std::byte*>(slice.data()), size};
                unlisted -= size;
                if (unlisted == 0) {
                    break;
                }
            }
            assert(unlisted == 0 && count <= vectors.size());
            std::size_t first = 0;
            std::size_t completed = 0;
            while (completed < bytes) {
                const auto transferred =
                    ::pwritev(descriptor_, vectors.data() + first, static_cast<int>(count - first),
                              static_cast<off_t>(offset + completed));
                if (transferred < 0) {
                    const int native_code = errno;
                    if (native_code == EINTR) {
                        continue;
                    }
                    return native_io_failure("write database file", native_code);
                }
                auto progress = static_cast<std::size_t>(transferred);
                if (progress == 0 || progress > bytes - completed) {
                    return failure_with_optional_text(ErrorCode::io, "invalid native vector write count");
                }
                completed += progress;
                while (first < count && progress >= vectors[first].iov_len) {
                    progress -= vectors[first++].iov_len;
                }
                if (progress != 0) {
                    auto& current = vectors[first];
                    current.iov_base = static_cast<std::byte*>(current.iov_base) + progress;
                    current.iov_len -= progress;
                }
            }
            return {};
        }
        for (const auto slice : slices) {
            const auto part = slice.first(std::min(slice.size(), bytes));
            if (auto written = write(offset, part); !written) {
                return written;
            }
            bytes -= part.size();
            if (bytes == 0) {
                break;
            }
            offset += part.size();
        }
        return {};
    }

    /// Validate an exact sparse interval before exposing it to hooks or to the filesystem.
    [[nodiscard]] Result<void> admit_hole(std::uint64_t offset, std::size_t bytes) const {
        if (auto admitted = admit_transfer(offset, bytes); !admitted) {
            return admitted;
        }
        if (bytes == 0) {
            return failure_with_optional_text(ErrorCode::invalid_argument, "empty sparse file range");
        }
        return {};
    }

    /// Deallocate one independently admitted absent extent on the owned descriptor.
    [[nodiscard]] Result<void> punch_hole(std::uint64_t offset, std::size_t bytes) {
        if (auto admitted = admit_hole(offset, bytes); !admitted) {
            return admitted;
        }
        fpunchhole_t range{};
        range.fp_offset = static_cast<off_t>(offset);
        range.fp_length = static_cast<off_t>(bytes);
        while (::fcntl(descriptor_, F_PUNCHHOLE, &range) == -1) {
            const int native_code = errno;
            if (native_code == ENOTSUP || native_code == ENOTTY) {
                return failure_with_optional_text(ErrorCode::unsupported, "sparse deallocation unavailable");
            }
            if (native_code != EINTR) {
                return native_io_failure("deallocate unreachable file range", native_code);
            }
        }
        return {};
    }

    /// Validate the target extent before requesting a checked truncate.
    [[nodiscard]] Result<void> resize(std::uint64_t bytes) {
        if (auto admitted = admit_resize(bytes); !admitted) {
            return admitted;
        }
        if (::ftruncate(descriptor_, static_cast<off_t>(bytes)) != 0) {
            const int native_code = errno;
            return native_io_failure("truncate database file", native_code);
        }
        return {};
    }

    /// Retry interrupted full synchronization and report any terminal error.
    [[nodiscard]] Result<void> sync() {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        // F_FULLFSYNC includes fsync before requesting the device-cache flush.
        // Failure must not select a weaker request; see ADR 0009.
        while (::fcntl(descriptor_, F_FULLFSYNC) == -1) {
            const int native_code = errno;
            if (native_code != EINTR) {
                return native_io_failure("fully synchronize database file", native_code);
            }
        }
        return {};
    }

  private:
    enum class ContiguousOperation { read, write };
    enum class ExistingMode { follow, no_follow };

    template <ContiguousOperation Operation>
    using TransferSpan =
        std::span<std::conditional_t<Operation == ContiguousOperation::read, std::byte, const std::byte>>;

    /// Advance only on a checked positive count and preserve the direction's failure outcome.
    template <ContiguousOperation Operation>
    [[nodiscard]] Result<void> transfer(std::uint64_t offset, TransferSpan<Operation> bytes) const {
        if (auto admitted = admit_transfer(offset, bytes.size()); !admitted) {
            return admitted;
        }
        constexpr bool is_read = Operation == ContiguousOperation::read;
        constexpr auto kMaxRequest = static_cast<std::size_t>(std::numeric_limits<ssize_t>::max());
        std::size_t completed = 0;
        while (completed != bytes.size()) {
            const auto pending = bytes.subspan(completed);
            const auto requested = std::min(pending.size(), kMaxRequest);
            const auto position = static_cast<off_t>(offset + completed);
            const auto transferred = [&] {
                if constexpr (is_read) {
                    return ::pread(descriptor_, pending.data(), requested, position);
                } else {
                    return ::pwrite(descriptor_, pending.data(), requested, position);
                }
            }();
            if (transferred < 0) {
                const int native_code = errno;
                if (native_code == EINTR) {
                    continue;
                }
                return native_io_failure(is_read ? "read database file" : "write database file", native_code);
            }
            if (transferred == 0) {
                return failure_with_optional_text(is_read ? ErrorCode::corruption : ErrorCode::io,
                                                  is_read ? "truncated database file"
                                                          : "zero-length database write");
            }
            if (static_cast<std::size_t>(transferred) > requested) {
                return failure_with_optional_text(ErrorCode::io,
                                                  is_read ? "native read exceeded its requested count"
                                                          : "native write exceeded its requested count");
            }
            completed += static_cast<std::size_t>(transferred);
        }
        return {};
    }

    /// Validate the native candidate before it becomes the published descriptor.
    [[nodiscard]] Result<bool> acquire_existing(const std::filesystem::path& path, ExistingMode mode) {
        const bool no_follow = mode == ExistingMode::no_follow;
        const int flags = O_RDWR | O_CLOEXEC | O_NONBLOCK | O_NOCTTY | (no_follow ? O_NOFOLLOW : 0);
        DarwinFile candidate;
        candidate.descriptor_ = ::open(path.c_str(), flags);
        if (!candidate.is_open()) {
            const int native_code = errno;
            if (no_follow && native_code == ENOENT) {
                return false;
            }
            return native_io_failure(no_follow ? "open existing database file" : "open database file",
                                     native_code);
        }
        struct stat status{};
        if (::fstat(candidate.descriptor_, &status) != 0) {
            const int native_code = errno;
            candidate.close_owned();
            return native_io_failure("inspect existing database file", native_code);
        }
        if (!S_ISREG(status.st_mode)) {
            candidate.close_owned();
            return failure_with_optional_text(ErrorCode::invalid_argument,
                                              "database path must name a regular file");
        }
        // The acquisition-only flags must not change subsequent positional transfers.
        if (::fcntl(candidate.descriptor_, F_SETFL, 0) == -1) {
            const int native_code = errno;
            candidate.close_owned();
            return native_io_failure("restore blocking database file status", native_code);
        }
        descriptor_ = std::exchange(candidate.descriptor_, -1);
        return true;
    }

    /// Close a candidate or published descriptor at most once.
    void close_owned() noexcept {
        if (const int descriptor = std::exchange(descriptor_, -1); descriptor >= 0) {
            ::close(descriptor);
        }
    }

    int descriptor_ = -1;
};

/// Install the staged inode by linking only to a new destination name.
[[nodiscard]] inline Result<void> darwin_install_new(const std::filesystem::path& staged,
                                                     const std::filesystem::path& target) {
    if (auto admitted = admit_native_path(staged); !admitted) {
        return admitted;
    }
    if (auto admitted = admit_native_path(target); !admitted) {
        return admitted;
    }
    if (::link(staged.c_str(), target.c_str()) != 0) {
        const int native_code = errno;
        if (native_code == EEXIST) {
            return failure_with_optional_text(ErrorCode::conflict, "database destination already exists");
        }
        return native_io_failure("install new database file", native_code);
    }
    return {};
}

/// Open and synchronize the containing directory, preserving the terminal error through close.
[[nodiscard]] inline Result<void> darwin_sync_parent(const std::filesystem::path& path) {
    if (auto admitted = admit_native_path(path); !admitted) {
        return admitted;
    }
    const auto parent = path.has_parent_path() ? path.parent_path() : std::filesystem::path{"."};
    const int descriptor = ::open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (descriptor < 0) {
        const int native_code = errno;
        return native_io_failure("open database directory", native_code);
    }
    int result = 0;
    int saved_errno = 0;
    do {
        result = ::fsync(descriptor);
        saved_errno = errno;
    } while (result != 0 && saved_errno == EINTR);
    ::close(descriptor);
    errno = saved_errno;
    if (result != 0) {
        return native_io_failure("synchronize database directory", saved_errno);
    }
    return {};
}

} // namespace glifistore::platform::detail
