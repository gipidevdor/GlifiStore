#pragma once

#include "glifistore/error.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace glifistore::storage {

struct Snapshot {
    std::uint64_t generation = 0;
    std::vector<std::byte> payload;
};

/// Experimental single-owner file. Commit errors can be indeterminate; reopen to reconcile.
/// Container v2 persists changed logical pages; the caller still supplies a complete payload.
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

  private:
    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage
