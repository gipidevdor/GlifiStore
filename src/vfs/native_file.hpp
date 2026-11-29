#pragma once

#include "glifistore/error.hpp"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <span>
#include <string>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace glifistore::vfs::detail {

inline Error make_error(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

inline Error io_error(std::string operation) {
#ifdef _WIN32
    return make_error(ErrorCode::io,
                      std::move(operation) + ": Windows error " + std::to_string(GetLastError()));
#else
    return make_error(ErrorCode::io, std::move(operation) + ": " + std::strerror(errno));
#endif
}

class NativeFile {
  public:
    NativeFile() = default;

    ~NativeFile() {
        close();
    }

    NativeFile(const NativeFile&) = delete;
    NativeFile& operator=(const NativeFile&) = delete;

    [[nodiscard]] Result<bool> open(const std::filesystem::path& path) {
#ifdef _WIN32
        handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle_ == INVALID_HANDLE_VALUE) {
            return std::unexpected(io_error("open database file"));
        }
        return GetLastError() != ERROR_ALREADY_EXISTS;
#else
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
#endif
    }

    [[nodiscard]] Result<void> lock() {
#ifdef _WIN32
        OVERLAPPED overlapped{};
        if (!LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, MAXDWORD, MAXDWORD,
                        &overlapped)) {
            if (GetLastError() == ERROR_LOCK_VIOLATION) {
                return std::unexpected(make_error(ErrorCode::busy, "database is already open"));
            }
            return std::unexpected(io_error("lock database"));
        }
#else
        if (::flock(descriptor_, LOCK_EX | LOCK_NB) != 0) {
            if (errno == EWOULDBLOCK || errno == EAGAIN) {
                return std::unexpected(make_error(ErrorCode::busy, "database is already open"));
            }
            return std::unexpected(io_error("lock database"));
        }
#endif
        return {};
    }

    [[nodiscard]] Result<std::uint64_t> size() const {
#ifdef _WIN32
        LARGE_INTEGER value{};
        if (!GetFileSizeEx(handle_, &value)) {
            return std::unexpected(io_error("size database file"));
        }
        return static_cast<std::uint64_t>(value.QuadPart);
#else
        struct stat status{};
        if (::fstat(descriptor_, &status) != 0) {
            return std::unexpected(io_error("size database file"));
        }
        if (status.st_size < 0) {
            return std::unexpected(make_error(ErrorCode::corruption, "negative database file size"));
        }
        return static_cast<std::uint64_t>(status.st_size);
#endif
    }

    [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> bytes) const {
        std::size_t completed = 0;
        while (completed != bytes.size()) {
#ifdef _WIN32
            LARGE_INTEGER position{};
            position.QuadPart = static_cast<LONGLONG>(offset + completed);
            if (!SetFilePointerEx(handle_, position, nullptr, FILE_BEGIN)) {
                return std::unexpected(io_error("seek database file"));
            }
            DWORD transferred = 0;
            const auto remaining =
                static_cast<DWORD>(std::min<std::size_t>(bytes.size() - completed, MAXDWORD));
            if (!ReadFile(handle_, bytes.data() + completed, remaining, &transferred, nullptr)) {
                return std::unexpected(io_error("read database file"));
            }
#else
            const auto transferred = ::pread(descriptor_, bytes.data() + completed, bytes.size() - completed,
                                             static_cast<off_t>(offset + completed));
            if (transferred < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return std::unexpected(io_error("read database file"));
            }
#endif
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
#ifdef _WIN32
            LARGE_INTEGER position{};
            position.QuadPart = static_cast<LONGLONG>(offset + completed);
            if (!SetFilePointerEx(handle_, position, nullptr, FILE_BEGIN)) {
                return std::unexpected(io_error("seek database file"));
            }
            DWORD transferred = 0;
            const auto remaining =
                static_cast<DWORD>(std::min<std::size_t>(bytes.size() - completed, MAXDWORD));
            if (!WriteFile(handle_, bytes.data() + completed, remaining, &transferred, nullptr)) {
                return std::unexpected(io_error("write database file"));
            }
#else
            const auto transferred = ::pwrite(descriptor_, bytes.data() + completed, bytes.size() - completed,
                                              static_cast<off_t>(offset + completed));
            if (transferred < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return std::unexpected(io_error("write database file"));
            }
#endif
            if (transferred == 0) {
                return std::unexpected(make_error(ErrorCode::io, "zero-length database write"));
            }
            completed += static_cast<std::size_t>(transferred);
        }
        return {};
    }

    [[nodiscard]] Result<void> resize(std::uint64_t bytes) {
#ifdef _WIN32
        LARGE_INTEGER position{};
        position.QuadPart = static_cast<LONGLONG>(bytes);
        if (!SetFilePointerEx(handle_, position, nullptr, FILE_BEGIN) || !SetEndOfFile(handle_)) {
            return std::unexpected(io_error("truncate database file"));
        }
#else
        if (::ftruncate(descriptor_, static_cast<off_t>(bytes)) != 0) {
            return std::unexpected(io_error("truncate database file"));
        }
#endif
        return {};
    }

    [[nodiscard]] Result<void> sync() {
#ifdef _WIN32
        if (!FlushFileBuffers(handle_)) {
            return std::unexpected(io_error("synchronize database file"));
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
#ifdef _WIN32
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
#else
        if (descriptor_ >= 0) {
            ::close(descriptor_);
            descriptor_ = -1;
        }
#endif
    }
#ifdef _WIN32
    HANDLE handle_ = INVALID_HANDLE_VALUE;
#else
    int descriptor_ = -1;
#endif
};

[[nodiscard]] inline Result<void> sync_parent(const std::filesystem::path& path) {
#ifdef _WIN32
    // Windows directory-entry persistence needs a separately qualified platform contract.
    static_cast<void>(path);
    return {};
#else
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
#endif
}

} // namespace glifistore::vfs::detail
