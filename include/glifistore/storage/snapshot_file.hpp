// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace glifistore {
class Database;

namespace concurrency {
class ParallelExecutor;
}

namespace detail {
struct DatabaseState;
class LegacyImportSource;
} // namespace detail
} // namespace glifistore

namespace glifistore::storage {

inline constexpr std::size_t kSnapshotPageBytes = 16 * 1024;

struct Snapshot {
    std::uint64_t generation = 0;
    std::vector<std::byte> payload;
};

struct SnapshotLayout {
    std::uint64_t generation;
    std::size_t payload_bytes;
};

struct SnapshotPageUpdate {
    std::uint64_t index;
    std::span<const std::byte> bytes;
};

struct SnapshotPatch {
    std::size_t offset;
    std::array<std::byte, 8> before;
    std::array<std::byte, 8> after;
};

/// Experimental single-owner file. Commit errors can be indeterminate; reopen to reconcile.
/// Container legacy persists changed logical pages from a complete payload or a bounded fixed patch.
class SnapshotFile {
    struct Impl;

    class ConstructionToken {
        friend class SnapshotFile;
        ConstructionToken() = default;

      public:
        ConstructionToken(const ConstructionToken&) = default;
    };

  public:
    /// Internal construction token keeps allocation inside the owning factory.
    explicit SnapshotFile(ConstructionToken, std::unique_ptr<Impl> impl);
    [[nodiscard]] static Result<std::unique_ptr<SnapshotFile>> open(const std::filesystem::path& path);
    ~SnapshotFile();
    SnapshotFile(const SnapshotFile&) = delete;
    SnapshotFile& operator=(const SnapshotFile&) = delete;
    [[nodiscard]] Result<Snapshot> read();
    [[nodiscard]] Result<SnapshotLayout> layout() const;
    /// Copies one already-validated logical page into exactly kSnapshotPageBytes.
    /// Uses the cached generation and leaves the destination untouched on rejection.
    [[nodiscard]] Result<void> read_page(std::uint64_t index, std::uint64_t expected_generation,
                                         std::span<std::byte> destination) const;
    [[nodiscard]] Result<void> commit(std::span<const std::byte> payload, std::uint64_t next_generation);
    /// Commit an exclusive snapshot. Move its payload into the cache on success.
    /// The snapshot is preserved if the operation returns an error.
    [[nodiscard]] Result<void> commit_owned(Snapshot&& next);
    /// Commit one or two ordered, disjoint eight-byte edits against the cached payload.
    /// The immutable input must remain live through the synchronous call.
    [[nodiscard]] Result<void> commit_fixed(std::span<const SnapshotPatch> patches,
                                            std::uint64_t next_generation);
    /// Commit a nonempty sorted batch of full after-images at the current payload extent.
    /// Image bytes must remain immutable and live through the synchronous call.
    [[nodiscard]] Result<void> commit_page_images(std::span<const SnapshotPageUpdate> updates,
                                                  std::uint64_t next_generation);

  private:
    friend class ::glifistore::Database;
    friend struct ::glifistore::detail::DatabaseState;
    friend class ::glifistore::detail::LegacyImportSource;

    struct ParallelPreparation {
        concurrency::ParallelExecutor* executor = nullptr;
        bool compare_pages = false;
        bool checksum = false;
        std::size_t minimum_wal_frames = 0;
        ::glifistore::detail::DatabaseState* database = nullptr;
        concurrency::ParallelExecutor* (*try_executor)(::glifistore::detail::DatabaseState&) noexcept =
            nullptr;
    };

    /// Borrow only during database admission or private legacy import before publication.
    [[nodiscard]] const Snapshot& opened_snapshot() const noexcept;
    /// The caller retains the file and executor owners until all preparation callbacks join.
    [[nodiscard]] Result<void> commit_owned_with_executor(Snapshot&& next, ParallelPreparation preparation);

    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage
