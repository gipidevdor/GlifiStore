#pragma once

#include "storage/v3/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace glifistore::vfs::detail {
class NativeFile;
}

namespace glifistore::storage::v3 {

enum class WalState { empty, incomplete, complete };

struct WalScan {
    WalState state;
    std::optional<WalHeader> header;
    bool contains_reserve = false;
};

// The serialized owner keeps the WAL unchanged throughout admission and replay.
// Successful classification of a complete WAL checks every stored frame and its footer.
[[nodiscard]] Result<WalScan> inspect_wal(const vfs::detail::NativeFile& wal, std::uint64_t wal_quota,
                                          std::uint64_t file_quota);

[[nodiscard]] Result<PageHeader> read_main_page(const vfs::detail::NativeFile& main, const Anchor& anchor,
                                                PageRef ref, std::span<std::byte, kPageBytes> image);

// The caller has admitted a complete WAL with frames only for the contiguous new tail.
[[nodiscard]] Result<PageHeader> read_append_overlay_page(const vfs::detail::NativeFile& main,
                                                          const vfs::detail::NativeFile& wal,
                                                          const WalHeader& header, PageRef ref,
                                                          std::span<std::byte, kPageBytes> image);

// Caller verifies anchor, allocator and target-boundary binding and synchronizes WAL before applying.
// This step writes data pages. The owner subsequently writes the publication anchors and retires WAL.
[[nodiscard]] Result<void> apply_wal_frames(vfs::detail::NativeFile& main, const vfs::detail::NativeFile& wal,
                                            const WalHeader& header);

} // namespace glifistore::storage::v3
