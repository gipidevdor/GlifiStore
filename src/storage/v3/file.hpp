#pragma once

#include "storage/v3/wire.hpp"

#include <filesystem>
#include <memory>
#include <span>

namespace glifistore::storage::v3 {

struct Limits {
    std::uint64_t main_bytes = kMaxFileOffset;
    std::uint64_t wal_bytes = std::uint64_t{1} << 30;
};

/// Internal, exclusively open v3 owner. Callers serialize all operations on one handle.
class File {
    struct Impl;

    class ConstructionToken {
        friend class File;
        ConstructionToken() = default;
    };

  public:
    explicit File(ConstructionToken, std::unique_ptr<Impl> impl) noexcept;
    ~File();
    File(const File&) = delete;
    File& operator=(const File&) = delete;

    /// The caller reserves the main and WAL names in the destination namespace.
    [[nodiscard]] static Result<std::unique_ptr<File>> create(const std::filesystem::path& path,
                                                              Identity identity, Limits limits = {});
    [[nodiscard]] static Result<std::unique_ptr<File>> open(const std::filesystem::path& path,
                                                            Limits limits = {});

    [[nodiscard]] Result<Anchor> anchor() const;
    [[nodiscard]] Result<RootSet> root_set() const;
    /// Copies one checked page. A rejected call leaves the destination untouched.
    [[nodiscard]] Result<void> read_page(PageRef ref, PageKind kind, std::span<std::byte> destination) const;
    /// The initial writer admits contiguous new IDs above the current high water.
    /// Submitted images must remain immutable until the synchronous call returns.
    [[nodiscard]] Result<void> commit(const Anchor& target, std::span<const PageImage> images);

  private:
    std::unique_ptr<Impl> impl_;
};

} // namespace glifistore::storage::v3
