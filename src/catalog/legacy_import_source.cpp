// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/legacy_import_source.hpp"

#include "catalog/paged_catalog.hpp"
#include "core/state.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <new>
#include <span>
#include <string>
#include <system_error>
#include <utility>

namespace glifistore::detail {
namespace {

using storage::SnapshotFile;
using vfs::detail::NativeFile;

constexpr std::uint64_t kLegacyPageBytes = storage::kSnapshotPageBytes;
constexpr std::uint64_t kLegacyMinimumMainBytes = 2 * kLegacyPageBytes;
constexpr std::uint64_t kLegacyMaximumMainBytes = std::uint64_t{1} << 30;
// Storage legacy admits 4,096 full-page frames with 16-byte frame headers.
constexpr std::uint64_t kLegacyMaximumWalBytes = 128 + 4096 * (kLegacyPageBytes + 16) + 32;

/// Derives the sidecar WAL path from its source main path.
std::filesystem::path wal_name(std::filesystem::path main) {
    main += ".wal";
    return main;
}

class ScratchDirectory {
  public:
    /// Takes ownership of the exclusively reserved scratch directory.
    explicit ScratchDirectory(std::filesystem::path path) noexcept : path_(std::move(path)) {}

    ScratchDirectory(const ScratchDirectory&) = delete;
    ScratchDirectory& operator=(const ScratchDirectory&) = delete;

    /// Attempt cleanup when explicit removal did not release the scratch directory.
    ~ScratchDirectory() try {
        if (!path_.empty()) {
            std::error_code ignored;
            std::filesystem::remove_all(path_, ignored);
        }
    } catch (...) {

        // Cleanup is best effort during unwinding. The explicit success path reports removal errors.
    }

    /// Returns the private main-file path used for replay.
    [[nodiscard]] std::filesystem::path main() const {
        return path_ / "legacy.gsdb";
    }

    /// Removes the private directory and clears cleanup ownership on success.
    [[nodiscard]] Result<void> remove() {
        std::error_code failure;
        std::filesystem::remove_all(path_, failure);
        if (failure) {
            return std::unexpected(
                Error{ErrorCode::io, "remove private legacy import files: " + failure.message()});
        }
        path_.clear();
        return {};
    }

  private:
    std::filesystem::path path_;
};

/// Copies the locked extent into a new private file in bounded chunks.
[[nodiscard]] Result<void> copy_locked_file(const NativeFile& input, const std::filesystem::path& destination,
                                            std::uint64_t extent) {
    NativeFile output;
    const auto created = output.open(destination);
    if (!created) {
        return std::unexpected(created.error());
    }
    if (!*created) {
        return std::unexpected(Error{ErrorCode::conflict, "private legacy import file already exists"});
    }
    constexpr std::size_t kCopyBytes = 64 * 1024;
    std::array<std::byte, kCopyBytes> bytes;
    for (std::uint64_t offset = 0; offset < extent;) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(bytes.size(), extent - offset));
        auto chunk = std::span{bytes}.first(count);
        if (auto read = input.read(offset, chunk); !read) {
            return std::unexpected(std::move(read.error()));
        }
        if (auto written = output.write(offset, chunk); !written) {
            return std::unexpected(std::move(written.error()));
        }
        offset += count;
    }
    return {};
}

/// Checks the recovered generation and clears source-specific physical witnesses.
[[nodiscard]] Result<CatalogState> decode_recovered(std::uint64_t generation,
                                                    std::span<const std::byte> payload) {
    if (payload.empty()) {
        if (generation != 0) {
            return std::unexpected(Error{ErrorCode::corruption, "missing legacy catalog payload"});
        }
        return CatalogState{};
    }
    auto decoded = is_paged_catalog(payload) ? decode_paged_catalog(payload) : decode_catalog(payload);
    if (!decoded) {
        return decoded;
    }
    if (decoded->generation != generation) {
        return std::unexpected(Error{ErrorCode::corruption, "legacy catalog generation mismatch"});
    }
    // Future storage owners must derive their coordinates from the destination format.
    decoded->paged_root.reset();
    for (auto& [name, table] : decoded->tables) {
        table.fixed_point_layout.reset();
    }
    return decoded;
}

} // namespace

struct LegacyImportSource::Impl {
    NativeFile main;
    NativeFile wal;
    CatalogState catalog;
};

/// Takes ownership of the locked source handles and decoded catalog.
LegacyImportSource::LegacyImportSource(ConstructionToken, std::unique_ptr<Impl> impl) noexcept
    : impl_(std::move(impl)) {}

LegacyImportSource::~LegacyImportSource() = default;

/// Borrows the stable catalog while the import source remains live.
[[nodiscard]] const CatalogState& LegacyImportSource::catalog() const noexcept {
    return impl_->catalog;
}

/// Locks the source, replays a bounded private copy and retains the decoded state.
[[nodiscard]] Result<std::unique_ptr<LegacyImportSource>>
LegacyImportSource::open(const std::filesystem::path& source, const std::filesystem::path& scratch_parent,
                         std::uint64_t scratch_budget) try {
    auto impl = std::make_unique<Impl>();
    const auto main_exists = impl->main.open_existing(source);
    if (!main_exists) {
        return std::unexpected(main_exists.error());
    }
    if (!*main_exists) {
        return std::unexpected(Error{ErrorCode::io, "legacy source main does not exist"});
    }
    if (auto locked = impl->main.lock(); !locked) {
        return std::unexpected(std::move(locked.error()));
    }
    const auto wal_exists = impl->wal.open_existing(wal_name(source));
    if (!wal_exists) {
        return std::unexpected(wal_exists.error());
    }
    std::uint64_t wal_extent = 0;
    if (*wal_exists) {
        if (auto locked = impl->wal.lock(); !locked) {
            return std::unexpected(std::move(locked.error()));
        }
        const auto extent = impl->wal.size();
        if (!extent) {
            return std::unexpected(extent.error());
        }
        wal_extent = *extent;
    }
    const auto main_extent = impl->main.size();
    if (!main_extent) {
        return std::unexpected(main_extent.error());
    }
    if (*main_extent < kLegacyMinimumMainBytes || *main_extent > kLegacyMaximumMainBytes ||
        wal_extent > kLegacyMaximumWalBytes) {
        return std::unexpected(Error{ErrorCode::corruption, "legacy source exceeds legacy physical bounds"});
    }
    // Every page that extends main during validated replay is present in the copied WAL.
    if (*main_extent > scratch_budget || wal_extent > (scratch_budget - *main_extent) / 2) {
        return std::unexpected(Error{ErrorCode::limit, "legacy import exceeds scratch byte budget"});
    }
    auto directory = vfs::detail::create_private_scratch(scratch_parent);
    if (!directory) {
        return std::unexpected(std::move(directory.error()));
    }
    ScratchDirectory scratch(std::move(*directory));
    const auto copy = scratch.main();
    if (auto copied = copy_locked_file(impl->main, copy, *main_extent); !copied) {
        return std::unexpected(std::move(copied.error()));
    }
    if (*wal_exists) {
        if (auto copied = copy_locked_file(impl->wal, wal_name(copy), wal_extent); !copied) {
            return std::unexpected(std::move(copied.error()));
        }
    }

    auto recovered = SnapshotFile::open(copy);
    if (!recovered) {
        auto error = std::move(recovered.error());
        if (error.code == ErrorCode::indeterminate) {
            error.code = ErrorCode::io;
        }
        return std::unexpected(std::move(error));
    }
    const auto snapshot = (*recovered)->opened_snapshot();
    auto catalog = decode_recovered(snapshot.generation, snapshot.payload);
    recovered->reset();
    if (!catalog) {
        return std::unexpected(std::move(catalog.error()));
    }
    if (auto removed = scratch.remove(); !removed) {
        return std::unexpected(std::move(removed.error()));
    }
    impl->catalog = std::move(*catalog);
    return std::make_unique<LegacyImportSource>(ConstructionToken{}, std::move(impl));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, "insufficient memory to read legacy source"});
} catch (const std::exception& exception) {
    return std::unexpected(Error{ErrorCode::io, std::string("read legacy source: ") + exception.what()});
}

} // namespace glifistore::detail
