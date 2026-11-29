#include "platform/target.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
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
static_assert(sizeof(NativeFile) == sizeof(platform::NativeFileBackend));
static_assert(alignof(NativeFile) == alignof(platform::NativeFileBackend));
static_assert((platform::kOperatingSystem == platform::OperatingSystem::windows) ==
              (platform::kBackendFamily == platform::BackendFamily::windows));
static_assert((platform::kOperatingSystem == platform::OperatingSystem::macos) ==
              (platform::kFileSync == platform::SyncPrimitive::full_fsync));
static_assert((platform::kOperatingSystem == platform::OperatingSystem::linux) ==
              (platform::kFileSync == platform::SyncPrimitive::fsync));
static_assert((platform::kOperatingSystem == platform::OperatingSystem::windows) ==
              (platform::kFileSync == platform::SyncPrimitive::flush_file_buffers));
static_assert((platform::kBackendFamily == platform::BackendFamily::posix) ==
              (platform::kDirectorySync == platform::DirectorySync::fsync));
static_assert((platform::kBackendFamily == platform::BackendFamily::posix) ==
              (platform::kOffsetIo == platform::OffsetIo::positional));

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

struct Scratch {
    std::filesystem::path directory;

    Scratch() {
        const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const char* home = std::getenv("HOME");
        const char* local = std::getenv("LOCALAPPDATA");
        require(configured || home || local, "configure a test scratch directory");
        const auto root = configured ? std::filesystem::path(configured)
                          : home     ? std::filesystem::path(home) / ".cache/glifistore-tests"
                                     : std::filesystem::path(local) / "GlifiStore/tests";
        directory =
            root / ("vfs-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        require(std::filesystem::create_directories(directory), "create unique VFS scratch");
    }

    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};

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

void failed_open(const std::filesystem::path& root) {
    NativeFile file;
    const auto opened = file.open(root / "missing-parent" / "file.dat");
    require(!opened && opened.error().code == ErrorCode::io, "missing parent returns the native I/O class");
    if constexpr (platform::kDirectorySync == platform::DirectorySync::fsync) {
        const auto synced = glifistore::vfs::detail::sync_parent(root / "missing-parent" / "file.dat");
        require(!synced && synced.error().code == ErrorCode::io,
                "missing directory cannot report sync success");
    }
}

} // namespace

int main() {
    try {
        const Scratch scratch;
        exclusive_ownership(scratch.directory / "ownership.dat");
        transfers_and_resize(scratch.directory / "transfers.dat");
        failed_open(scratch.directory);
        std::cout << "Native VFS contract passed: target=" << platform::kOperatingSystemName
                  << ", backend=" << platform::kBackendFamilyName
                  << "; syscall results only, no physical durability qualification\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
