// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "platform/io_admission.hpp"
#include "platform/target.hpp"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <filesystem>
#include <limits>
#include <span>
#include <string_view>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace glifistore::platform::detail {

/// Retain the captured errno with the failed operation in one diagnostic.
inline Error io_error(std::string_view operation, int native_code) {
    return native_io_error(operation, "errno ", native_code);
}

class DarwinFile {
  public:
    DarwinFile() = default;

    /// Close the descriptor if acquisition completed before destruction.
    ~DarwinFile() {
        if (descriptor_ >= 0) {
            ::close(descriptor_);
        }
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
            return std::unexpected(Error{ErrorCode::closed, "native file is not open"});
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

    /// Reject a requested extent that cannot be passed to ftruncate.
    [[nodiscard]] Result<void> admit_resize(std::uint64_t bytes) const {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        if (bytes > maximum_offset()) {
            return std::unexpected(Error{ErrorCode::limit, "native file size exceeds representable extent"});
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
            return std::unexpected(io_error("create database file", create_error));
        }
        descriptor_ = ::open(path.c_str(), O_RDWR | O_CLOEXEC);
        if (descriptor_ < 0) {
            const int native_code = errno;
            return std::unexpected(io_error("open database file", native_code));
        }
        return false;
    }

    /// Open without following the last symlink and distinguish absence from failure.
    [[nodiscard]] Result<bool> open_existing(const std::filesystem::path& path) {
        if (auto admitted = admit_open(path); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        descriptor_ = ::open(path.c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW);
        if (descriptor_ >= 0) {
            return true;
        }
        const int native_code = errno;
        if (native_code == ENOENT) {
            return false;
        }
        return std::unexpected(io_error("open existing database file", native_code));
    }

    /// Acquire a nonblocking exclusive lock and map contention to busy.
    [[nodiscard]] Result<void> lock() {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        if (::flock(descriptor_, LOCK_EX | LOCK_NB) != 0) {
            const int native_code = errno;
            if (native_code == EWOULDBLOCK) {
                return std::unexpected(Error{ErrorCode::busy, "database is already open"});
            }
            return std::unexpected(io_error("lock database", native_code));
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
            return std::unexpected(io_error("size database file", native_code));
        }
        if (status.st_size < 0) {
            return std::unexpected(Error{ErrorCode::corruption, "negative database file size"});
        }
        return static_cast<std::uint64_t>(status.st_size);
    }

    /// Loop over bounded positional reads and distinguish an interrupted call from early EOF.
    [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> bytes) const {
        if (auto admitted = admit_transfer(offset, bytes.size()); !admitted) {
            return admitted;
        }
        std::size_t completed = 0;
        while (completed != bytes.size()) {
            const auto requested = std::min(bytes.size() - completed,
                                            static_cast<std::size_t>(std::numeric_limits<ssize_t>::max()));
            const auto transferred = ::pread(descriptor_, bytes.data() + completed, requested,
                                             static_cast<off_t>(offset + completed));
            if (transferred < 0) {
                const int native_code = errno;
                if (native_code == EINTR) {
                    continue;
                }
                return std::unexpected(io_error("read database file", native_code));
            }
            if (transferred == 0) {
                return std::unexpected(Error{ErrorCode::corruption, "truncated database file"});
            }
            if (static_cast<std::size_t>(transferred) > requested) {
                return std::unexpected(Error{ErrorCode::io, "native read exceeded its requested count"});
            }
            completed += static_cast<std::size_t>(transferred);
        }
        return {};
    }

    /// Loop over bounded positional writes and require each successful call to advance.
    [[nodiscard]] Result<void> write(std::uint64_t offset, std::span<const std::byte> bytes) {
        if (auto admitted = admit_transfer(offset, bytes.size()); !admitted) {
            return admitted;
        }
        std::size_t completed = 0;
        while (completed != bytes.size()) {
            const auto requested = std::min(bytes.size() - completed,
                                            static_cast<std::size_t>(std::numeric_limits<ssize_t>::max()));
            const auto transferred = ::pwrite(descriptor_, bytes.data() + completed, requested,
                                              static_cast<off_t>(offset + completed));
            if (transferred < 0) {
                const int native_code = errno;
                if (native_code == EINTR) {
                    continue;
                }
                return std::unexpected(io_error("write database file", native_code));
            }
            if (transferred == 0) {
                return std::unexpected(Error{ErrorCode::io, "zero-length database write"});
            }
            if (static_cast<std::size_t>(transferred) > requested) {
                return std::unexpected(Error{ErrorCode::io, "native write exceeded its requested count"});
            }
            completed += static_cast<std::size_t>(transferred);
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
            return std::unexpected(io_error("truncate database file", native_code));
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
                return std::unexpected(io_error("fully synchronize database file", native_code));
            }
        }
        return {};
    }

  private:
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
            return std::unexpected(Error{ErrorCode::conflict, "database destination already exists"});
        }
        return std::unexpected(io_error("install new database file", native_code));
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
        return std::unexpected(io_error("open database directory", native_code));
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
        return std::unexpected(io_error("synchronize database directory", saved_errno));
    }
    return {};
}

} // namespace glifistore::platform::detail
