// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"
#include "platform/native_file.hpp"
#ifdef GLIFISTORE_VFS_FAULT_TESTING
#include "vfs/fault_hook.hpp"

#include <concepts>
#endif

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <new>
#include <span>
#include <system_error>
#include <utility>

namespace glifistore::vfs::detail {

class NativeFile {
  public:
    static constexpr auto kMaxWriteSlices = platform::NativeFileBackend::kMaxWriteSlices;

    NativeFile() = default;

    ~NativeFile() = default;

    NativeFile(const NativeFile&) = delete;
    NativeFile& operator=(const NativeFile&) = delete;
    NativeFile(NativeFile&&) = delete;
    NativeFile& operator=(NativeFile&&) = delete;

    /// Open through the backend with exclusive creation attempted first.
    [[nodiscard]] Result<bool> open(const std::filesystem::path& path) {
        return open_path(path, false);
    }

    /// Require an existing path and report absence without creating an entry.
    [[nodiscard]] Result<bool> open_existing(const std::filesystem::path& path) {
        return open_path(path, true);
    }

    /// The caller owns the temporary directory exclusively until acquisition returns.
    [[nodiscard]] Result<void> open_unlinked_scratch(const std::filesystem::path& directory) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        auto observed = directory / platform::NativeFileBackend::kPrivateScratchName;
#endif
        auto opened = backend_.open_unlinked_scratch(directory);
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (opened) {
            observed_path_ = std::move(observed);
        }
#endif
        return opened;
    }

  private:
    /// Capture the observed path before opening and retain it only for an acquired handle.
    [[nodiscard]] Result<bool> open_path(const std::filesystem::path& path, bool existing_only) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (auto admitted = backend_.admit_open(path); !admitted) {
            return std::unexpected(std::move(admitted.error()));
        }
        std::filesystem::path observed;
        try {
            observed = path;
        } catch (const std::bad_alloc&) {
            return glifistore::detail::failure_with_optional_text(
                ErrorCode::limit, "insufficient memory for observed native path");
        }
#endif
        auto opened = existing_only ? backend_.open_existing(path) : backend_.open(path);
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (opened && (!existing_only || *opened)) {
            observed_path_ = std::move(observed);
        }
#endif
        return opened;
    }

  public:
    /// Delegate exclusive nonblocking lock admission to the native handle.
    [[nodiscard]] Result<void> lock() {
        return backend_.lock();
    }

    /// Read the current extent from the acquired descriptor.
    [[nodiscard]] Result<std::uint64_t> size() const {
        return backend_.size();
    }

    /// Delegate exact transfer with the backend's checked offset and completion loop.
    [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> bytes) const {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (auto admitted = backend_.admit_transfer(offset, bytes.size()); !admitted) {
            return admitted;
        }
        const auto before = testing::observe(
            {testing::Operation::read, testing::Boundary::before, observed_path_, offset, bytes.size(), 0});
        if (before.effect != testing::Effect::proceed) {
            assert(before.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(before.effect));
        }
        if (auto transferred = backend_.read(offset, bytes); !transferred) {
            return transferred;
        }
        const auto after = testing::observe({testing::Operation::read, testing::Boundary::after,
                                             observed_path_, offset, bytes.size(), bytes.size()});
        if (after.effect != testing::Effect::proceed) {
            assert(after.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(after.effect));
        }
        return {};
#else
        return backend_.read(offset, bytes);
#endif
    }

    /// Check the range before hooks, then expose a completed transfer or an injected prefix failure.
    [[nodiscard]] Result<void> write(std::uint64_t offset, std::span<const std::byte> bytes) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (auto admitted = backend_.admit_transfer(offset, bytes.size()); !admitted) {
            return admitted;
        }
        return observe_write(offset, bytes.size(),
                             [&](std::size_t count) { return backend_.write(offset, bytes.first(count)); });
#else
        return backend_.write(offset, bytes);
#endif
    }

    /// Expose a private scatter input as the same single checked positional write.
    [[nodiscard]] Result<void> write_slices(std::uint64_t offset,
                                            std::span<const std::span<const std::byte>> slices) {
        auto requested = backend_.admit_write_slices(offset, slices);
        if (!requested) {
            return std::unexpected(std::move(requested.error()));
        }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        return observe_write(offset, *requested, [&](std::size_t count) {
            return backend_.write_admitted_slices(offset, slices, count);
        });
#else
        return backend_.write_admitted_slices(offset, slices, *requested);
#endif
    }

#ifdef GLIFISTORE_VFS_FAULT_TESTING
  private:
    /// Narrow only the completed extent, leaving the observer's original bytes and offset intact.
    template <std::invocable<std::size_t> Transfer>
    [[nodiscard]] Result<void> observe_write(std::uint64_t offset, std::size_t requested, Transfer transfer) {
        const auto decision = testing::observe(
            {testing::Operation::write, testing::Boundary::before, observed_path_, offset, requested, 0});
        auto count = requested;
        if (decision.effect == testing::Effect::write_prefix) {
            assert(decision.prefix_bytes < requested);
            count = decision.prefix_bytes;
        } else if (decision.effect != testing::Effect::proceed) {
            return std::unexpected(testing::injected_error(decision.effect));
        }
        if (auto written = transfer(count); !written) {
            return written;
        }
        if (decision.effect == testing::Effect::write_prefix) {
            // This notification describes the selected fault's completed prefix;
            // the operation is already committed to returning failure.
            static_cast<void>(testing::observe({testing::Operation::write, testing::Boundary::partial,
                                                observed_path_, offset, requested, count}));
            return std::unexpected(testing::injected_error(testing::Effect::fail_io));
        }
        const auto after = testing::observe(
            {testing::Operation::write, testing::Boundary::after, observed_path_, offset, requested, count});
        if (after.effect != testing::Effect::proceed) {
            assert(after.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(after.effect));
        }
        return {};
    }
#endif

  public:
    /// Expose only admitted sparse requests to the maintenance fault observer.
    [[nodiscard]] Result<void> punch_hole(std::uint64_t offset, std::size_t bytes) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (auto admitted = backend_.admit_hole(offset, bytes); !admitted) {
            return admitted;
        }
        const auto before = testing::observe(
            {testing::Operation::punch_hole, testing::Boundary::before, observed_path_, offset, bytes, 0});
        if (before.effect != testing::Effect::proceed) {
            assert(before.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(before.effect));
        }
#endif
        if (auto released = backend_.punch_hole(offset, bytes); !released) {
            return released;
        }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        const auto after = testing::observe(
            {testing::Operation::punch_hole, testing::Boundary::after, observed_path_, offset, bytes, bytes});
        if (after.effect != testing::Effect::proceed) {
            assert(after.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(after.effect));
        }
#endif
        return {};
    }

    /// Expose hook boundaries around native truncation after checking the target extent.
    [[nodiscard]] Result<void> resize(std::uint64_t bytes) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (auto admitted = backend_.admit_resize(bytes); !admitted) {
            return admitted;
        }
        const auto before = testing::observe(
            {testing::Operation::resize, testing::Boundary::before, observed_path_, 0, bytes, 0});
        if (before.effect != testing::Effect::proceed) {
            assert(before.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(before.effect));
        }
#endif
        if (auto resized = backend_.resize(bytes); !resized) {
            return resized;
        }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        const auto after = testing::observe(
            {testing::Operation::resize, testing::Boundary::after, observed_path_, 0, bytes, bytes});
        if (after.effect != testing::Effect::proceed) {
            assert(after.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(after.effect));
        }
#endif
        return {};
    }

    /// Expose hook boundaries around the backend's required full-file synchronization.
    [[nodiscard]] Result<void> sync() {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (auto admitted = backend_.admit_owned(); !admitted) {
            return admitted;
        }
        const auto before =
            testing::observe({testing::Operation::sync, testing::Boundary::before, observed_path_, 0, 0, 0});
        if (before.effect != testing::Effect::proceed) {
            assert(before.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(before.effect));
        }
#endif
        if (auto synced = backend_.sync(); !synced) {
            return synced;
        }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        const auto after =
            testing::observe({testing::Operation::sync, testing::Boundary::after, observed_path_, 0, 0, 0});
        if (after.effect != testing::Effect::proceed) {
            assert(after.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(after.effect));
        }
#endif
        return {};
    }

  private:
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    std::filesystem::path observed_path_;
#endif
    platform::NativeFileBackend backend_;
};

/// Expose failure cuts before and after the parent's directory synchronization.
[[nodiscard]] inline Result<void> sync_parent(const std::filesystem::path& path) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    if (auto admitted = platform::detail::admit_native_path(path); !admitted) {
        return admitted;
    }
    const auto before =
        testing::observe({testing::Operation::sync_parent, testing::Boundary::before, path, 0, 0, 0});
    if (before.effect != testing::Effect::proceed) {
        assert(before.effect != testing::Effect::write_prefix);
        return std::unexpected(testing::injected_error(before.effect));
    }
#endif
    if (auto synced = platform::backend_sync_parent(path); !synced) {
        return synced;
    }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    const auto after =
        testing::observe({testing::Operation::sync_parent, testing::Boundary::after, path, 0, 0, 0});
    if (after.effect != testing::Effect::proceed) {
        assert(after.effect != testing::Effect::write_prefix);
        return std::unexpected(testing::injected_error(after.effect));
    }
#endif
    return {};
}

/// Delegate non-replacing publication to the platform's native installation primitive.
[[nodiscard]] inline Result<void> install_new(const std::filesystem::path& staged,
                                              const std::filesystem::path& target) {
    return platform::backend_install_new(staged, target);
}

/// Create a platform-owned scratch directory beneath the admitted parent.
[[nodiscard]] inline Result<std::filesystem::path>
create_private_scratch(const std::filesystem::path& parent) {
    return platform::create_private_scratch(parent);
}

/// Acquire a scratch descriptor with no filesystem entry left to reopen.
[[nodiscard]] inline Result<std::unique_ptr<NativeFile>> open_private_scratch_file() try {
    std::error_code error;
    const auto parent = std::filesystem::temp_directory_path(error);
    if (error) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::io,
                                                              "locate private scratch directory");
    }
    auto file = std::make_unique<NativeFile>();
    auto directory = create_private_scratch(parent);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }

    struct RemoveDirectory {
        const std::filesystem::path& path;
        bool active = true;

        ~RemoveDirectory() {
            if (active) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup{*directory};

    if (auto opened = file->open_unlinked_scratch(*directory); !opened) {
        return std::unexpected(std::move(opened.error()));
    }
    std::filesystem::remove(*directory, error);
    if (error) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::io,
                                                              "retire private scratch directory");
    }
    cleanup.active = false;
    return file;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::vfs::detail
