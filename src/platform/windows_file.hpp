#pragma once

#include "glifistore/error.hpp"
#include "platform/io_admission.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <span>
#include <string_view>
#include <utility>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace glifistore::platform::detail {

inline Error io_error(std::string_view operation, DWORD native_code) {
    return native_io_error(operation, "Windows error ", native_code);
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

    [[nodiscard]] static constexpr std::uint64_t maximum_offset() noexcept {
        return native_offset_limit<LONGLONG>();
    }

    [[nodiscard]] bool is_open() const noexcept {
        return handle_ != INVALID_HANDLE_VALUE;
    }

    [[nodiscard]] Result<void> admit_open(const std::filesystem::path& path) const {
        return admit_native_open(is_open(), path);
    }

    [[nodiscard]] Result<void> admit_owned() const {
        if (!is_open()) {
            return std::unexpected(Error{ErrorCode::closed, "native file is not open"});
        }
        return {};
    }

    [[nodiscard]] Result<void> admit_transfer(std::uint64_t offset, std::size_t bytes) const {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        return admit_native_range<LONGLONG>(offset, bytes);
    }

    [[nodiscard]] Result<void> admit_resize(std::uint64_t bytes) const {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        if (bytes > maximum_offset()) {
            return std::unexpected(Error{ErrorCode::limit, "native file size exceeds representable extent"});
        }
        return {};
    }

    [[nodiscard]] Result<bool> open(const std::filesystem::path& path) {
        if (auto admitted = admit_open(path); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        const DWORD native_code = GetLastError();
        if (handle_ == INVALID_HANDLE_VALUE) {
            return std::unexpected(io_error("open database file", native_code));
        }
        return native_code != ERROR_ALREADY_EXISTS;
    }

    [[nodiscard]] Result<bool> open_existing(const std::filesystem::path& path) {
        if (auto admitted = admit_open(path); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (is_open()) {
            return true;
        }
        const DWORD native_code = GetLastError();
        if (native_code == ERROR_FILE_NOT_FOUND || native_code == ERROR_PATH_NOT_FOUND) {
            return false;
        }
        return std::unexpected(io_error("open existing database file", native_code));
    }

    [[nodiscard]] Result<void> lock() {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        OVERLAPPED overlapped{};
        if (!LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, MAXDWORD, MAXDWORD,
                        &overlapped)) {
            const DWORD native_code = GetLastError();
            if (native_code == ERROR_LOCK_VIOLATION) {
                return std::unexpected(Error{ErrorCode::busy, "database is already open"});
            }
            return std::unexpected(io_error("lock database", native_code));
        }
        return {};
    }

    [[nodiscard]] Result<std::uint64_t> size() const {
        if (auto admitted = admit_owned(); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        LARGE_INTEGER value{};
        if (!GetFileSizeEx(handle_, &value)) {
            const DWORD native_code = GetLastError();
            return std::unexpected(io_error("size database file", native_code));
        }
        if (value.QuadPart < 0) {
            return std::unexpected(Error{ErrorCode::corruption, "negative database file size"});
        }
        return static_cast<std::uint64_t>(value.QuadPart);
    }

    [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> bytes) const {
        if (auto admitted = admit_transfer(offset, bytes.size()); !admitted) {
            return admitted;
        }
        std::size_t completed = 0;
        while (completed != bytes.size()) {
            LARGE_INTEGER position{};
            position.QuadPart = static_cast<LONGLONG>(offset + completed);
            if (!SetFilePointerEx(handle_, position, nullptr, FILE_BEGIN)) {
                const DWORD native_code = GetLastError();
                return std::unexpected(io_error("seek database file", native_code));
            }
            DWORD transferred = 0;
            const auto remaining =
                static_cast<DWORD>(std::min<std::size_t>(bytes.size() - completed, MAXDWORD));
            if (!ReadFile(handle_, bytes.data() + completed, remaining, &transferred, nullptr)) {
                const DWORD native_code = GetLastError();
                return std::unexpected(io_error("read database file", native_code));
            }
            if (transferred == 0) {
                return std::unexpected(Error{ErrorCode::corruption, "truncated database file"});
            }
            if (transferred > remaining) {
                return std::unexpected(Error{ErrorCode::io, "native read exceeded its requested count"});
            }
            completed += static_cast<std::size_t>(transferred);
        }
        return {};
    }

    [[nodiscard]] Result<void> write(std::uint64_t offset, std::span<const std::byte> bytes) {
        if (auto admitted = admit_transfer(offset, bytes.size()); !admitted) {
            return admitted;
        }
        std::size_t completed = 0;
        while (completed != bytes.size()) {
            LARGE_INTEGER position{};
            position.QuadPart = static_cast<LONGLONG>(offset + completed);
            if (!SetFilePointerEx(handle_, position, nullptr, FILE_BEGIN)) {
                const DWORD native_code = GetLastError();
                return std::unexpected(io_error("seek database file", native_code));
            }
            DWORD transferred = 0;
            const auto remaining =
                static_cast<DWORD>(std::min<std::size_t>(bytes.size() - completed, MAXDWORD));
            if (!WriteFile(handle_, bytes.data() + completed, remaining, &transferred, nullptr)) {
                const DWORD native_code = GetLastError();
                return std::unexpected(io_error("write database file", native_code));
            }
            if (transferred == 0) {
                return std::unexpected(Error{ErrorCode::io, "zero-length database write"});
            }
            if (transferred > remaining) {
                return std::unexpected(Error{ErrorCode::io, "native write exceeded its requested count"});
            }
            completed += static_cast<std::size_t>(transferred);
        }
        return {};
    }

    [[nodiscard]] Result<void> resize(std::uint64_t bytes) {
        if (auto admitted = admit_resize(bytes); !admitted) {
            return admitted;
        }
        LARGE_INTEGER position{};
        position.QuadPart = static_cast<LONGLONG>(bytes);
        if (!SetFilePointerEx(handle_, position, nullptr, FILE_BEGIN) || !SetEndOfFile(handle_)) {
            const DWORD native_code = GetLastError();
            return std::unexpected(io_error("truncate database file", native_code));
        }
        return {};
    }

    [[nodiscard]] Result<void> sync() {
        if (auto admitted = admit_owned(); !admitted) {
            return admitted;
        }
        if (!FlushFileBuffers(handle_)) {
            const DWORD native_code = GetLastError();
            return std::unexpected(io_error("synchronize database file", native_code));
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
    if (auto admitted = admit_native_path(path); !admitted) {
        return admitted;
    }
    // Windows directory-entry persistence needs a separately qualified platform contract.
    static_cast<void>(path);
    return {};
}

} // namespace glifistore::platform::detail
