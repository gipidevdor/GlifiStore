#pragma once

#include "glifistore/error.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <utility>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace glifistore::platform::detail {

inline Error make_error(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

inline Error io_error(std::string operation) {
    return make_error(ErrorCode::io,
                      std::move(operation) + ": Windows error " + std::to_string(GetLastError()));
}

class WindowsFile {
  public:
    WindowsFile() = default;

    ~WindowsFile() {
        close();
    }

    WindowsFile(const WindowsFile&) = delete;
    WindowsFile& operator=(const WindowsFile&) = delete;
    WindowsFile(WindowsFile&&) = delete;
    WindowsFile& operator=(WindowsFile&&) = delete;

    [[nodiscard]] Result<bool> open(const std::filesystem::path& path) {
        handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle_ == INVALID_HANDLE_VALUE) {
            return std::unexpected(io_error("open database file"));
        }
        return GetLastError() != ERROR_ALREADY_EXISTS;
    }

    [[nodiscard]] Result<void> lock() {
        OVERLAPPED overlapped{};
        if (!LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, MAXDWORD, MAXDWORD,
                        &overlapped)) {
            if (GetLastError() == ERROR_LOCK_VIOLATION) {
                return std::unexpected(make_error(ErrorCode::busy, "database is already open"));
            }
            return std::unexpected(io_error("lock database"));
        }
        return {};
    }

    [[nodiscard]] Result<std::uint64_t> size() const {
        LARGE_INTEGER value{};
        if (!GetFileSizeEx(handle_, &value)) {
            return std::unexpected(io_error("size database file"));
        }
        return static_cast<std::uint64_t>(value.QuadPart);
    }

    [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> bytes) const {
        std::size_t completed = 0;
        while (completed != bytes.size()) {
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
            if (transferred == 0) {
                return std::unexpected(make_error(ErrorCode::io, "zero-length database write"));
            }
            completed += static_cast<std::size_t>(transferred);
        }
        return {};
    }

    [[nodiscard]] Result<void> resize(std::uint64_t bytes) {
        LARGE_INTEGER position{};
        position.QuadPart = static_cast<LONGLONG>(bytes);
        if (!SetFilePointerEx(handle_, position, nullptr, FILE_BEGIN) || !SetEndOfFile(handle_)) {
            return std::unexpected(io_error("truncate database file"));
        }
        return {};
    }

    [[nodiscard]] Result<void> sync() {
        if (!FlushFileBuffers(handle_)) {
            return std::unexpected(io_error("synchronize database file"));
        }
        return {};
    }

  private:
    void close() {
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
    }

    HANDLE handle_ = INVALID_HANDLE_VALUE;
};

[[nodiscard]] inline Result<void> windows_sync_parent(const std::filesystem::path& path) {
    // Windows directory-entry persistence needs a separately qualified platform contract.
    static_cast<void>(path);
    return {};
}

} // namespace glifistore::platform::detail
