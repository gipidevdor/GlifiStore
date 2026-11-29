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
}

namespace glifistore::storage {

struct Snapshot {
    std::uint64_t generation = 0;
    std::vector<std::byte> payload;
};

struct SnapshotPatch {
    std::size_t offset;
    std::array<std::byte, 8> before;
    std::array<std::byte, 8> after;
};

/// Experimental single-owner file. Commit errors can be indeterminate; reopen to reconcile.
/// Container v2 persists changed logical pages from a complete payload or a bounded fixed patch.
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
    [[nodiscard]] Result<void> commit(std::span<const std::byte> payload, std::uint64_t next_generation);
    /// Commit an exclusive snapshot. Move its payload into the cache on success.
    /// The snapshot is preserved if the operation returns an error.
    [[nodiscard]] Result<void> commit_owned(Snapshot&& next);
    /// Commit one or two ordered, disjoint eight-byte edits against the cached payload.
    /// The immutable input must remain live through the synchronous call.
    [[nodiscard]] Result<void> commit_fixed(std::span<const SnapshotPatch> patches,
                                            std::uint64_t next_generation);

  private:
    friend class ::glifistore::Database;

    /// Borrow only during Database::open while the freshly opened file is unpublished.
    [[nodiscard]] const Snapshot& opened_snapshot() const noexcept;

    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage
