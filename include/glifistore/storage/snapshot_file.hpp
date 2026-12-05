// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Legacy snapshot ownership, recovery and page-based commits.
 *  @ingroup api_storage
 */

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

/** @brief Logical page size of the legacy snapshot container in bytes.
 *  @ingroup api_storage
 */
inline constexpr std::size_t kSnapshotPageBytes = 16 * 1024;

/** @brief Generation number and owning copy of its logical payload.
 *  @ingroup api_storage
 */
struct Snapshot {
    std::uint64_t generation = 0;   ///< Snapshot generation, initially zero.
    std::vector<std::byte> payload; ///< Logical bytes without final-page padding.
};

/** @brief Value copy of the generation and size of the current logical payload.
 *  @ingroup api_storage
 */
struct SnapshotLayout {
    std::uint64_t generation;  ///< Current generation.
    std::size_t payload_bytes; ///< Logical length in bytes.
};

/** @brief Borrowed replacement image for one logical page.
 *  @ingroup api_storage
 */
struct SnapshotPageUpdate {
    std::uint64_t index;              ///< Zero-based index within the current payload.
    std::span<const std::byte> bytes; ///< Full page image, including canonical zero padding.
};

/** @brief Checked in-place replacement of eight logical payload bytes.
 *  @ingroup api_storage
 */
struct SnapshotPatch {
    std::size_t offset;              ///< Zero-based byte offset within the payload.
    std::array<std::byte, 8> before; ///< Bytes expected at the current generation.
    std::array<std::byte, 8> after;  ///< Replacement bytes.
};

/** @brief Exclusive owner of a recoverable legacy snapshot file and its write-ahead log.
 *  @ingroup api_storage
 *
 *  Serialize calls on the owner externally. Each commit takes the next generation and advances
 *  the owner's cached generation on success. An invalid next generation or an exhausted
 *  generation counter returns `ErrorCode::conflict`. After `ErrorCode::indeterminate`, release the
 *  owner and reopen the file to recover and inspect the resulting generation before retrying an update.
 */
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

    /** @brief Open or create the snapshot and recover any pending WAL.
     *  @param path Main file path. The companion log is opened at the same path with `.wal` appended.
     *  @return The unique owner with both file locks and a validated cached payload.
     *  An already held lock results in `ErrorCode::busy`.
     */
    [[nodiscard]] static Result<std::unique_ptr<SnapshotFile>> open(const std::filesystem::path& path);

    /// Release the file handles and locks held by this owner.
    ~SnapshotFile();
    SnapshotFile(const SnapshotFile&) = delete;
    SnapshotFile& operator=(const SnapshotFile&) = delete;

    /// Return an owning copy of the current snapshot, or `ErrorCode::indeterminate` after an uncertain commit.
    [[nodiscard]] Result<Snapshot> read();

    /// Read the cached generation and logical payload length without copying the payload.
    [[nodiscard]] Result<SnapshotLayout> layout() const;

    /** @brief Copy one cached logical page and zero-fill its final-page padding.
     *  @param index Zero-based page index in the current payload.
     *  @param expected_generation Generation the caller expects to read.
     *  @param destination Writable span of exactly kSnapshotPageBytes, borrowed for this call.
     *  @return `ErrorCode::conflict` when the generation differs. Rejection leaves the destination untouched.
     */
    [[nodiscard]] Result<void> read_page(std::uint64_t index, std::uint64_t expected_generation,
                                         std::span<std::byte> destination) const;

    /** @brief Commit a complete logical payload up to 320 MiB.
     *  @param payload Logical bytes borrowed and kept immutable for the synchronous call.
     *  @param next_generation Generation immediately following the current one.
     */
    [[nodiscard]] Result<void> commit(std::span<const std::byte> payload, std::uint64_t next_generation);

    /** @brief Commit an exclusive snapshot and move its payload into the cache on success.
     *  @param next Snapshot with the next generation. A returned error preserves this argument.
     */
    [[nodiscard]] Result<void> commit_owned(Snapshot&& next);

    /** @brief Commit one or two ordered and disjoint patches within the current payload extent.
     *  @param patches Patches kept alive and immutable throughout the synchronous call.
     *  @param next_generation Generation immediately following the current one.
     *  @return `ErrorCode::conflict` when a patch's expected bytes differ or the generation is stale.
     */
    [[nodiscard]] Result<void> commit_fixed(std::span<const SnapshotPatch> patches,
                                            std::uint64_t next_generation);

    /** @brief Commit a nonempty batch of full page replacements within the current payload extent.
     *  @param updates Replacement images in strictly increasing index order. Keep the span and
     *  its image bytes alive and immutable throughout the synchronous call.
     *  @param next_generation Generation immediately following the current one.
     *  @return `ErrorCode::invalid_argument` for invalid page images or nonzero final-page padding.
     */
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

    struct OpenedSnapshot {
        std::uint64_t generation;
        std::span<const std::byte> payload;
    };

    /// Borrow only during database admission or private legacy import before publication.
    [[nodiscard]] OpenedSnapshot opened_snapshot() const noexcept;
    /// The caller retains the file and executor owners until all preparation callbacks join.
    [[nodiscard]] Result<void> commit_owned_with_executor(Snapshot&& next, ParallelPreparation preparation);

    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage
