#pragma once

#include "glifistore/error.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <span>
#include <string>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace glifistore::platform::detail {

inline Error make_error(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

inline Error io_error(std::string operation) {
    return make_error(ErrorCode::io, std::move(operation) + ": " + std::strerror(errno));
}

class PosixFile {
  public:
    PosixFile() = default;

    ~PosixFile() {
        close();
    }

    PosixFile(const PosixFile&) = delete;
    PosixFile& operator=(const PosixFile&) = delete;
    PosixFile(PosixFile&&) = delete;
    PosixFile& operator=(PosixFile&&) = delete;

    [[nodiscard]] Result<bool> open(const std::filesystem::path& path) {
        descriptor_ = ::open(path.c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (descriptor_ >= 0) {
            return true;
        }
        if (errno != EEXIST) {
            return std::unexpected(io_error("create database file"));
        }
        descriptor_ = ::open(path.c_str(), O_RDWR | O_CLOEXEC);
        if (descriptor_ < 0) {
            return std::unexpected(io_error("open database file"));
        }
        return false;
    }

    [[nodiscard]] Result<void> lock() {
        if (::flock(descriptor_, LOCK_EX | LOCK_NB) != 0) {
            if (errno == EWOULDBLOCK || errno == EAGAIN) {
                return std::unexpected(make_error(ErrorCode::busy, "database is already open"));
            }
            return std::unexpected(io_error("lock database"));
        }
        return {};
    }

    [[nodiscard]] Result<std::uint64_t> size() const {
        struct stat status{};
        if (::fstat(descriptor_, &status) != 0) {
            return std::unexpected(io_error("size database file"));
        }
        if (status.st_size < 0) {
            return std::unexpected(make_error(ErrorCode::corruption, "negative database file size"));
        }
        return static_cast<std::uint64_t>(status.st_size);
    }

    [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> bytes) const {
        std::size_t completed = 0;
        while (completed != bytes.size()) {
            const auto transferred = ::pread(descriptor_, bytes.data() + completed, bytes.size() - completed,
                                             static_cast<off_t>(offset + completed));
            if (transferred < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return std::unexpected(io_error("read database file"));
            }
            if (transferred == 0) {
                return std::unexpected(make_error(ErrorCode::corruption, "truncated database file"));
            }
            completed += static_cast<std::size_t>(transferred);
        }
        return {};
    }

    [[nodiscard]] Result<void> write(std::uint64_t offset, std::span<const std::byte> bytes) {
        std::size_t completed = 0;
        while (completed != bytes.size()) {
            const auto transferred = ::pwrite(descriptor_, bytes.data() + completed, bytes.size() - completed,
                                              static_cast<off_t>(offset + completed));
            if (transferred < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return std::unexpected(io_error("write database file"));
            }
            if (transferred == 0) {
                return std::unexpected(make_error(ErrorCode::io, "zero-length database write"));
            }
            completed += static_cast<std::size_t>(transferred);
        }
        return {};
    }

    [[nodiscard]] Result<void> resize(std::uint64_t bytes) {
        if (::ftruncate(descriptor_, static_cast<off_t>(bytes)) != 0) {
            return std::unexpected(io_error("truncate database file"));
        }
        return {};
    }

    [[nodiscard]] Result<void> sync() {
#if defined(__APPLE__)
        // F_FULLFSYNC includes fsync before requesting the device-cache flush.
        // Failure must not select a weaker request; see ADR 0009.
        while (::fcntl(descriptor_, F_FULLFSYNC) == -1) {
            if (errno != EINTR) {
                return std::unexpected(io_error("fully synchronize database file"));
            }
        }
#else
        while (::fsync(descriptor_) != 0) {
            if (errno != EINTR) {
                return std::unexpected(io_error("synchronize database file"));
            }
        }
#endif
        return {};
    }

  private:
    void close() {
        if (descriptor_ >= 0) {
            ::close(descriptor_);
            descriptor_ = -1;
        }
    }

    int descriptor_ = -1;
};

[[nodiscard]] inline Result<void> posix_sync_parent(const std::filesystem::path& path) {
    const auto parent = path.has_parent_path() ? path.parent_path() : std::filesystem::path{"."};
    const int descriptor = ::open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (descriptor < 0) {
        return std::unexpected(io_error("open database directory"));
    }
    int result = 0;
    do {
        result = ::fsync(descriptor);
    } while (result != 0 && errno == EINTR);
    const int saved_errno = errno;
    ::close(descriptor);
    errno = saved_errno;
    if (result != 0) {
        return std::unexpected(io_error("synchronize database directory"));
    }
    return {};
}

} // namespace glifistore::platform::detail
