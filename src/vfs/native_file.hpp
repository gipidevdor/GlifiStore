#pragma once

#include "glifistore/error.hpp"
#include "platform/native_file.hpp"
#ifdef GLIFISTORE_VFS_FAULT_TESTING
#include "vfs/fault_hook.hpp"
#endif

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

namespace glifistore::vfs::detail {

class NativeFile {
  public:
    NativeFile() = default;

    ~NativeFile() = default;

    NativeFile(const NativeFile&) = delete;
    NativeFile& operator=(const NativeFile&) = delete;
    NativeFile(NativeFile&&) = delete;
    NativeFile& operator=(NativeFile&&) = delete;

    [[nodiscard]] Result<bool> open(const std::filesystem::path& path) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        observed_path_ = path;
#endif
        return backend_.open(path);
    }

    [[nodiscard]] Result<void> lock() {
        return backend_.lock();
    }

    [[nodiscard]] Result<std::uint64_t> size() const {
        return backend_.size();
    }

    [[nodiscard]] Result<void> read(std::uint64_t offset, std::span<std::byte> bytes) const {
        return backend_.read(offset, bytes);
    }

    [[nodiscard]] Result<void> write(std::uint64_t offset, std::span<const std::byte> bytes) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        const auto requested = bytes.size();
        const auto decision = testing::observe(
            {testing::Operation::write, testing::Boundary::before, observed_path_, offset, requested, 0});
        if (decision.effect == testing::Effect::write_prefix) {
            assert(decision.prefix_bytes < bytes.size());
            bytes = bytes.first(decision.prefix_bytes);
        } else if (decision.effect != testing::Effect::proceed) {
            return std::unexpected(testing::injected_error(decision.effect));
        }
#endif
        if (auto written = backend_.write(offset, bytes); !written) {
            return written;
        }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        if (decision.effect == testing::Effect::write_prefix) {
            // This notification describes the selected fault's completed prefix;
            // the operation is already committed to returning failure.
            static_cast<void>(testing::observe({testing::Operation::write, testing::Boundary::partial,
                                                observed_path_, offset, requested, bytes.size()}));
            return std::unexpected(testing::injected_error(testing::Effect::fail_io));
        }
        const auto after = testing::observe({testing::Operation::write, testing::Boundary::after,
                                             observed_path_, offset, requested, bytes.size()});
        if (after.effect != testing::Effect::proceed) {
            assert(after.effect != testing::Effect::write_prefix);
            return std::unexpected(testing::injected_error(after.effect));
        }
#endif
        return {};
    }

    [[nodiscard]] Result<void> resize(std::uint64_t bytes) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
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

    [[nodiscard]] Result<void> sync() {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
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

[[nodiscard]] inline Result<void> sync_parent(const std::filesystem::path& path) {
    return platform::backend_sync_parent(path);
}

} // namespace glifistore::vfs::detail
