// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/file.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"
#include "storage/paged/reachability.hpp"
#include "storage/paged/reclamation_census.hpp"
#include "storage/paged/replay.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <concepts>
#include <functional>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace glifistore::storage::paged {
namespace {

using vfs::detail::NativeFile;
using Anchors = std::array<std::optional<Anchor>, 2>;
constexpr std::size_t kMaxCacheFrames = 64U * 1024U * 1024U / kPageBytes;
constexpr std::size_t kMaxCachePins = 4096;
constexpr std::size_t kSmallCacheFrames = 16;
constexpr std::size_t kCommitFrames = 8;
constexpr std::size_t kResidentWritePages = 17;
constexpr std::uint64_t kLargeStagedCommitThreshold = 256;
constexpr auto kLargeTransferPages =
    (kLargeStagedCommitFrames * kWalFrameBytes + kPageBytes - 1) / kPageBytes;
static_assert(sizeof(PageImage) == kPageBytes && 2 * kLargeStagedCommitFrames <= NativeFile::kMaxWriteSlices);
static_assert(kLargeTransferPages == 33);

// Fresh-tail intent transfers contiguous image bytes without the redo vector's slice limit.
constexpr std::size_t kLargeCowTransferPages = 2 * kLargeStagedCommitFrames;
static_assert(kLargeCowTransferPages * kPageBytes == 1024 * 1024);
static_assert(kLargeCowTransferPages >= kLargeTransferPages);

template <typename Read>
concept CommitImageRead =
    requires(const Read& read, std::uint64_t ordinal, std::span<std::byte, kPageBytes> scratch) {
        { read(ordinal, scratch) } -> std::same_as<Result<std::span<const std::byte, kPageBytes>>>;
    };

struct CommitWindow {
    std::span<const PageImage> images;
    bool resident; ///< The bytes remain owned and immutable through both commit phases.
};

template <typename Window>
concept CommitImageWindow = requires(const Window& window, std::uint64_t first, std::size_t count) {
    { window(first, count) } -> std::same_as<Result<CommitWindow>>;
};

/// Advance only complete synchronous windows. A failed speculative large read
/// settles the ordinary smaller windows before reporting its original failure.
template <CommitImageWindow Window, typename Visit, typename Recover>
    requires requires(const Visit& visit, const Recover& recover, std::uint64_t first, std::size_t count,
                      CommitWindow images) {
        { visit(first, images) } -> std::same_as<Result<void>>;
        { recover(first, count) } -> std::same_as<Result<void>>;
    }
[[nodiscard]] Result<void> visit_commit_image_windows(const Window& window, std::uint64_t first,
                                                      std::uint64_t remaining, std::size_t frames,
                                                      const Visit& visit, const Recover& recover) {
    while (remaining != 0) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, frames));
        auto images = window(first, count);
        if (!images) {
            const auto retry_frames =
                count > kLargeStagedCommitFrames ? kLargeStagedCommitFrames : kCommitFrames;
            auto resolved = count > kCommitFrames ? visit_commit_image_windows(window, first, count,
                                                                               retry_frames, visit, recover)
                                                  : recover(first, count);
            if (!resolved) {
                return resolved;
            }
            return std::unexpected(std::move(images.error()));
        }
        if (auto visited = visit(first, *images); !visited) {
            return visited;
        }
        first += count;
        remaining -= count;
    }
    return {};
}

/// Bound physical file, WAL, cache frame and pin capacities before opening.
[[nodiscard]] Result<void> admit_owner(Limits limits) {
    if (limits.main_bytes < kDataOffset || limits.main_bytes > kMaxFileOffset || limits.wal_bytes == 0 ||
        limits.wal_bytes > kMaxFileOffset || limits.cache_frames == 0 ||
        limits.cache_frames > kMaxCacheFrames || limits.cache_pins == 0 ||
        limits.cache_pins > kMaxCachePins || limits.snapshot_epochs < 2 ||
        limits.snapshot_epochs > kMaxRootEpochs || limits.tail_intent_min_frames == 0 ||
        limits.tail_intent_min_frames > kMaxWalFrames || limits.cow_commit_min_frames == 0 ||
        limits.cow_commit_min_frames > kMaxWalFrames) {
        return page_error(ErrorCode::invalid_argument, "invalid paged file limits");
    }
    return {};
}

/// Keep the same role check for a single-page transfer and a reached native window page.
[[nodiscard]] Result<PageHeader> require_page_kind(Result<PageHeader> page, PageKind kind) {
    if (!page) {
        return std::unexpected(std::move(page.error()));
    }
    if (page->kind != kind) {
        return page_error(ErrorCode::corruption, "paged page role mismatch");
    }
    return page;
}

/// Read a checked main page and reject an unexpected role.
[[nodiscard]] Result<PageHeader> read_typed_main_page(const NativeFile& main, const Anchor& current,
                                                      PageRef ref, PageKind kind,
                                                      std::span<std::byte, kPageBytes> image) {
    return require_page_kind(read_main_page(main, current, ref, image), kind);
}

/// Verify scratch before copying to the caller's admitted destination.
[[nodiscard]] Result<void> copy_typed_main_page(const NativeFile& main, const Anchor& owner, PageRef ref,
                                                PageKind kind, std::span<std::byte> destination) {
    PageImage bytes;
    if (auto read = read_typed_main_page(main, owner, ref, kind, bytes); !read) {
        return std::unexpected(std::move(read.error()));
    }
    std::ranges::copy(bytes, destination.begin());
    return {};
}

/// Derive the sidecar name by appending the WAL suffix.
std::filesystem::path wal_name(const std::filesystem::path& main) {
    auto result = main;
    result += ".wal";
    return result;
}

/// Preserve the diagnostic but classify the effects as requiring reconciliation.
std::unexpected<Error> indeterminate(Error error) {
    error.code = ErrorCode::indeterminate;
    return std::unexpected(std::move(error));
}

using CommitClock = std::chrono::steady_clock;

[[nodiscard]] std::uint64_t elapsed_ns(CommitClock::time_point start) noexcept {
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(CommitClock::now() - start);
    return static_cast<std::uint64_t>(elapsed.count());
}

/// Classify a successful submission from the publication actually encoded in the WAL.
[[nodiscard]] CommitProtocol publication_protocol(WalPublication publication) noexcept {
    switch (publication) {
    case WalPublication::ordinary:
        return CommitProtocol::ordinary_redo;
    case WalPublication::retained:
        return CommitProtocol::retained_redo;
    case WalPublication::deferred_home:
        return CommitProtocol::deferred_home;
    case WalPublication::cow_intent:
        return CommitProtocol::cow_intent;
    case WalPublication::tail_intent:
        return CommitProtocol::sealed_tail;
    }
    std::unreachable();
}

/// Lend read access only while the serialized writer transports its private successor.
class CommitReadOverlap {
  public:
    CommitReadOverlap(std::unique_lock<std::shared_mutex>* gate, CommitMetrics* sample)
        : gate_(gate), sample_(sample) {
        if (gate_) {
            gate_->unlock();
        }
    }

    CommitReadOverlap(const CommitReadOverlap&) = delete;
    CommitReadOverlap& operator=(const CommitReadOverlap&) = delete;

    ~CommitReadOverlap() {
        if (gate_) {
            // The caller retains independent writer ownership. Reacquire before any state settlement.
            const auto start = sample_ ? CommitClock::now() : CommitClock::time_point{};
            gate_->lock();
            if (sample_) {
                sample_->read_gate_wait_ns = elapsed_ns(start);
            }
        }
    }

  private:
    std::unique_lock<std::shared_mutex>* gate_;
    CommitMetrics* sample_;
};

struct StagedName {
    const std::filesystem::path& path;
    bool owned = false;

    /// Remove the still-owned staging name on scope exit.
    ~StagedName() {
        if (owned) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    }
};

/// Read both root slots independently and require at least one valid anchor.
[[nodiscard]] Result<Anchors> read_anchors(const NativeFile& main) {
    Anchors anchors{};
    PageImage bytes;
    for (std::size_t slot = 0; slot < anchors.size(); ++slot) {
        if (auto read = main.read(slot * kPageBytes, bytes); !read) {
            return std::unexpected(std::move(read.error()));
        }
        const auto decoded = decode_anchor(bytes);
        if (decoded) {
            anchors[slot] = *decoded;
        }
    }
    if (!anchors.front() && !anchors.back()) {
        return std::unexpected(Error{ErrorCode::corruption, "paged main has no valid anchor"});
    }
    return anchors;
}

/// Decode the root set and verify the immediate page roles it names.
template <typename Read>
    requires requires(const Read& read, PageRef ref, std::span<std::byte, kPageBytes> bytes) {
        { read(ref, bytes) } -> std::same_as<Result<PageHeader>>;
    }
[[nodiscard]] Result<RootSet> read_boundary(const Anchor& anchor, const Read& read) {
    if (anchor.generation == 0) {
        return RootSet{};
    }
    PageImage bytes;
    auto root_page = read(anchor.root, bytes);
    if (!root_page) {
        return std::unexpected(std::move(root_page.error()));
    }
    // The strategy just validated this exact image. Consume its body before reusing the scratch.
    auto roots = decode_checked_root_set(bytes, *root_page, anchor);
    if (!roots) {
        return std::unexpected(std::move(roots.error()));
    }
    const std::array roles{std::pair{roots->catalog, PageKind::catalog},
                           std::pair{roots->reusable, PageKind::reusable},
                           std::pair{roots->retirement, PageKind::retirement}};
    for (const auto& [ref, kind] : roles) {
        if (!ref.is_null()) {
            auto page = read(ref, bytes);
            if (!page) {
                return std::unexpected(std::move(page.error()));
            }
            if (page->kind != kind) {
                return std::unexpected(Error{ErrorCode::corruption, "paged root page role mismatch"});
            }
        }
    }
    return roots;
}

/// Resolve a root boundary using the admitted main-file reader.
[[nodiscard]] Result<RootSet> read_main_boundary(const NativeFile& file, const Anchor& anchor) {
    return read_boundary(anchor, [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) {
        return read_main_page(file, anchor, ref, bytes);
    });
}

/// Detect profiles that name reusable or retirement ledgers.
bool uses_allocation_ledgers(const RootSet& roots) noexcept {
    return !roots.reusable.is_null() || !roots.retirement.is_null();
}

/// Borrow only the credits counted by the checked root record.
std::span<const std::uint64_t> credits(const RootSet& roots) noexcept {
    return std::span{roots.credits}.first(roots.credit_count);
}

/// Apply the same range and reserve guards to current and retained roots.
[[nodiscard]] Result<void> admit_page_coordinates(const Anchor& anchor, const RootSet& roots, PageRef ref,
                                                  PageKind kind, std::size_t extent) {
    if (extent != kPageBytes || !valid_ref(anchor, ref)) {
        return page_error(ErrorCode::invalid_argument, "invalid paged page read arguments");
    }
    if (kind != PageKind::reserve && std::ranges::binary_search(credits(roots), ref.id)) {
        return page_error(ErrorCode::corruption, "paged content cannot reference a Reserve credit");
    }
    return {};
}

/// Visit the ordered difference after authorizing consumed as a subset of base.
template <typename Check>
    requires requires(const Check& check, std::uint64_t id) {
        { check(id) } -> std::same_as<Result<void>>;
    }
[[nodiscard]] Result<void> check_retained_credits(std::span<const std::uint64_t> base,
                                                  std::span<const std::uint64_t> consumed,
                                                  const Check& check) {
    for (const auto id : base) {
        if (!consumed.empty() && id == consumed.front()) {
            consumed = consumed.subspan(1);
        } else if (auto checked = check(id); !checked) {
            return checked;
        }
    }
    assert(consumed.empty());
    return {};
}

/// Verify that credits outside the overwritten set still name canonical Reserve pages.
[[nodiscard]] Result<void> verify_reserve_pages(const NativeFile& main, const Anchor& owner,
                                                std::span<const std::uint64_t> reserved,
                                                std::span<const std::uint64_t> overwritten = {}) {
    PageImage bytes;
    // A complete WAL can already have replaced an overwritten preimage during installation.
    return check_retained_credits(reserved, overwritten, [&](std::uint64_t id) -> Result<void> {
        auto offset = page_offset(id);
        if (!offset) {
            return std::unexpected(std::move(offset.error()));
        }
        if (auto read = main.read(*offset, bytes); !read) {
            return read;
        }
        const auto page = decode_page(bytes);
        if (!page || page->kind != PageKind::reserve || page->identity != owner.identity ||
            page->ref.id != id || !valid_ref(owner, page->ref)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged credit has no canonical Reserve page"});
        }
        return {};
    });
}

/// Identify the only non-Reserve address that the target may overwrite.
[[nodiscard]] PageRef reused_root(const WalHeader& header, const RootSet& base) noexcept {
    return header.target.root.id == base.previous_root.id ? base.previous_root : PageRef{};
}

/// Keep the retired RootSet out of the ordinary ordered Reserve differences.
[[nodiscard]] std::span<const std::uint64_t>
consumed_credits(const WalFrameLocations& locations, PageRef retired,
                 std::span<std::uint64_t, kRootCreditLimit> scratch) noexcept {
    const auto reused = locations.reused();
    if (!locations.reclaimed().empty()) {
        return {};
    }
    if (retired.is_null()) {
        return reused;
    }
    const auto copied =
        std::ranges::copy_if(reused, scratch.begin(), [&](std::uint64_t id) { return id != retired.id; });
    return scratch.first(static_cast<std::size_t>(copied.out - scratch.begin()));
}

/// Require the overwritten non-RootSet addresses to belong to the base credit set.
[[nodiscard]] Result<void> verify_consumed_credits(const RootSet& base,
                                                   std::span<const std::uint64_t> consumed, ErrorCode error) {
    if (!std::ranges::includes(credits(base), consumed)) {
        return std::unexpected(Error{error, "paged old frame is outside the base credit set"});
    }
    return {};
}

/// Check the target credit sequence after removing consumed entries and appending fresh ones.
[[nodiscard]] Result<void> verify_target_credits(const RootSet& base, const RootSet& target,
                                                 std::span<const std::uint64_t> consumed,
                                                 std::span<const std::uint64_t> fresh, ErrorCode error) {
    if (uses_allocation_ledgers(target)) {
        return std::unexpected(
            Error{ErrorCode::unsupported, "paged allocator ledgers are outside this profile"});
    }
    auto next = credits(target);
    const auto mismatch = [&] {
        return std::unexpected(Error{error, "paged target credits differ from the checked Reserve frames"});
    };
    if (next.size() + consumed.size() != base.credit_count + fresh.size()) {
        return mismatch();
    }
    auto checked = check_retained_credits(credits(base), consumed, [&](std::uint64_t id) -> Result<void> {
        if (next.empty() || next.front() != id) {
            return mismatch();
        }
        next = next.subspan(1);
        return {};
    });
    if (!checked) {
        return checked;
    }
    if (!std::ranges::equal(next, fresh)) {
        return mismatch();
    }
    return {};
}

/// Recover the complete predecessor descriptor admitted by an alternating RootSet.
[[nodiscard]] Anchor previous_anchor(const Anchor& owner, const RootSet& roots) noexcept {
    assert(owner.mode == AnchorMode::alternating && owner.generation != 0);
    return {owner.generation - 1, roots.previous_high_water, owner.identity, roots.previous_root,
            roots.previous_mode};
}

/// Reject an unrelated peer before reaching a historical page or its exact witness.
[[nodiscard]] bool possible_previous_anchor(const Anchor& owner, const Anchor& peer) noexcept {
    return owner.mode == AnchorMode::alternating && owner.generation != 0 &&
           peer.generation == owner.generation - 1 && peer.identity == owner.identity &&
           peer.high_water <= owner.high_water && peer.root.id != owner.root.id;
}

/// Bind the new witness to the exact base RootSet that remains intact through redo.
[[nodiscard]] Result<void> verify_root_transition(const WalHeader& header, const RootSet& target,
                                                  PageRef retired, ErrorCode error) {
    if (header.target.mode == AnchorMode::alternating) {
        if (previous_anchor(header.target, target) == header.base) {
            return {};
        }
        return page_error(error, "paged RootSet predecessor anchor differs from the base");
    }
    if (target.previous_root == header.base.root || (target.previous_root.is_null() && retired.is_null())) {
        return {};
    }
    return page_error(error, "paged RootSet predecessor differs from the base root");
}

/// Run the typed graph walk against an unchanged committed owner and enforce the maintenance work cap.
template <typename Visit>
[[nodiscard]] Result<void> inspect_content(const NativeFile& main, const Anchor& owner, const RootSet& roots,
                                           const Visit& visit, TableReachabilityCache* cache = nullptr) {
    if (owner.high_water > kMaxMaintenancePageIds) {
        return page_error(ErrorCode::limit, "paged reclamation exceeds the physical census limit");
    }
    std::uint64_t reads = 0;
    const ReachablePageReader read = [&](PageRef ref, PageKind kind,
                                         std::span<std::byte> bytes) -> Result<void> {
        if (!valid_content_ref(owner, ref)) {
            return page_error(ErrorCode::corruption, "paged reclamation graph reference escapes its root");
        }
        if (reads == kMaxMaintenancePageReads) {
            return page_error(ErrorCode::limit, "paged reclamation graph exceeds its read limit");
        }
        ++reads;
        if (auto visited = visit(ref.id); !visited) {
            return visited;
        }
        if (auto admitted = admit_page_coordinates(owner, roots, ref, kind, bytes.size()); !admitted) {
            return admitted;
        }
        const auto page = read_typed_main_page(main, owner, ref, kind, bytes.first<kPageBytes>());
        if (!page) {
            return std::unexpected(page.error());
        }
        return {};
    };
    if (!cache) {
        return walk_reachable_content(owner, roots, read);
    }
    ReachableContentReplay replay;
    try {
        replay = [&](std::span<const std::uint32_t> occupied, std::size_t visits) -> Result<bool> {
            if (visits > kMaxMaintenancePageReads - reads ||
                std::ranges::binary_search(occupied, owner.root.id) ||
                std::ranges::any_of(credits(roots), [&](const auto id) {
                    return std::ranges::binary_search(occupied, id);
                })) {
                // Ordinary traversal owns the exact first reached coordinate or budget error.
                return false;
            }
            reads += visits;
            for (const auto id : occupied) {
                if (auto marked = visit(id); !marked) {
                    return std::unexpected(std::move(marked.error()));
                }
            }
            return true;
        };
    } catch (const std::bad_alloc&) {
        return walk_reachable_content(owner, roots, read);
    }
    return walk_reachable_content(owner, roots, read, cache, replay);
}

/// Only a physical maintenance transition can publish Reserve images at existing addresses.
[[nodiscard]] Result<void> admit_reclamation(const WalHeader& header, const RootSet& base,
                                             const RootSet& target, const WalFrameLocations& locations,
                                             ErrorCode error) {
    const auto reclaimed = locations.reclaimed();
    if (reclaimed.empty()) {
        return {};
    }
    if (header.frame_count != reclaimed.size() + 1 || target.catalog != base.catalog ||
        target.previous_root != header.base.root || uses_allocation_ledgers(target) ||
        (reused_root(header, base).is_null() && header.target.root.id <= header.base.high_water)) {
        return page_error(error, "invalid paged reclamation transition");
    }
    if (std::ranges::any_of(reclaimed,
                            [&](auto id) { return reclamation_protected(header.base.root, base, id); }) ||
        target.credit_count != base.credit_count + reclaimed.size() ||
        !std::ranges::includes(credits(target), credits(base)) ||
        !std::ranges::includes(credits(target), reclaimed)) {
        return page_error(error, "paged reclamation credits differ from its admitted Reserve frames");
    }
    return {};
}

/// A raw commit or complete recovery must independently establish graph nonintersection.
[[nodiscard]] Result<void> verify_reclamation(const NativeFile& main, const WalHeader& header,
                                              const RootSet& base, const RootSet& target,
                                              const WalFrameLocations& locations, ErrorCode error) {
    if (auto admitted = admit_reclamation(header, base, target, locations, error); !admitted) {
        return admitted;
    }
    const auto reclaimed = locations.reclaimed();
    if (reclaimed.empty()) {
        return {};
    }
    return inspect_content(main, header.base, base, [&](std::uint64_t id) -> Result<void> {
        if (std::ranges::binary_search(reclaimed, id)) {
            return page_error(error, "paged reclamation overlaps the committed content graph");
        }
        return {};
    });
}

/// Check the witnessed page. A checked complete WAL can already be replacing this exact address.
[[nodiscard]] Result<void> verify_previous_root_page(const NativeFile& main, const Anchor& owner,
                                                     const RootSet& roots, PageRef applying = {}) {
    const auto previous = roots.previous_root;
    if (previous.is_null()) {
        return {};
    }
    const auto offset = page_offset(previous.id);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    PageImage bytes;
    if (auto read = main.read(*offset, bytes); !read) {
        return read;
    }
    auto page = decode_page(bytes);
    if (!page) {
        if (!applying.is_null()) {
            return {};
        }
        return std::unexpected(std::move(page.error()));
    }
    if (page->identity != owner.identity || page->kind != PageKind::root_set ||
        (page->ref != previous && (applying.is_null() || page->ref != applying))) {
        return page_error(ErrorCode::corruption, "paged predecessor does not name its RootSet page");
    }
    if (page->ref == previous) {
        const auto high_water = core::read_le<std::uint64_t>(
            std::span<const std::byte>{bytes}.subspan<kPageHeaderBytes + 8, 8>());
        if (high_water > owner.high_water) {
            return page_error(ErrorCode::corruption, "paged predecessor extent exceeds the selected root");
        }
        const auto predecessor = owner.mode == AnchorMode::alternating
                                     ? previous_anchor(owner, roots)
                                     : Anchor{previous.birth, high_water, owner.identity, previous};
        if (predecessor.high_water != high_water) {
            return page_error(ErrorCode::corruption, "paged predecessor extent differs from its anchor");
        }
        auto checked = decode_checked_root_set(bytes, *page, predecessor);
        if (!checked) {
            return std::unexpected(std::move(checked.error()));
        }
    }
    return {};
}

/// Check the installed owner independently of redo retirement and the anchor slots.
[[nodiscard]] Result<void> verify_current_boundary(const NativeFile& main, const Anchor& owner,
                                                   const RootSet& expected) {
    const auto roots = read_main_boundary(main, owner);
    if (!roots) {
        return std::unexpected(roots.error());
    }
    if (*roots != expected) {
        return page_error(ErrorCode::corruption, "paged current boundary changed");
    }
    if (auto checked = verify_reserve_pages(main, owner, credits(*roots)); !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    return verify_previous_root_page(main, owner, *roots);
}

/// A checkpointed owner admits exactly the installed pair and an empty log.
struct SettledBoundary {
    Anchor peer;
    std::uint64_t extent;
};

[[nodiscard]] Result<SettledBoundary> verify_settled_pair(const NativeFile& main, const NativeFile& wal,
                                                          const Anchor& owner, const RootSet& roots) {
    const auto redo = wal.size();
    if (!redo) {
        return std::unexpected(redo.error());
    }
    const auto physical = main.size();
    if (!physical) {
        return std::unexpected(physical.error());
    }
    const auto expected = main_extent(owner.high_water);
    if (*redo != 0 || !expected || *physical != *expected) {
        return page_error(ErrorCode::corruption, "paged settled extent changed");
    }
    const auto anchors = read_anchors(main);
    if (!anchors) {
        return std::unexpected(anchors.error());
    }
    const auto slot = static_cast<std::size_t>(owner.generation % 2);
    const auto& peer = (*anchors)[1 - slot];
    if ((*anchors)[slot] != owner || !peer ||
        (*peer != owner &&
         (!possible_previous_anchor(owner, *peer) || *peer != previous_anchor(owner, roots)))) {
        return page_error(ErrorCode::corruption, "paged settled anchor pair differs");
    }
    return SettledBoundary{*peer, *physical};
}

/// Match a complete recovery record only to its exact base/target or an admitted stale base peer.
[[nodiscard]] Result<const Anchor*> recovery_stale_peer(const Anchors& anchors, const WalHeader& header) {
    const auto bound = [&](const std::optional<Anchor>& root) {
        return !root || *root == header.base || *root == header.target;
    };
    if (bound(anchors.front()) && bound(anchors.back())) {
        return nullptr;
    }
    const auto base_slot = static_cast<std::size_t>(header.base.generation % 2);
    const auto& base = anchors[base_slot];
    const auto& peer = anchors[1 - base_slot];
    if (!base || *base != header.base || !peer || !possible_previous_anchor(header.base, *peer)) {
        return page_error(ErrorCode::corruption, "paged WAL and main anchors disagree");
    }
    return &*peer;
}

/// Retain a surviving exact anchor binding while recovery repairs the other copy.
[[nodiscard]] std::size_t recovery_first_slot(const Anchors& anchors, const WalHeader& header) noexcept {
    const auto bound = [&](const std::optional<Anchor>& root) {
        return !root || *root == header.base || *root == header.target;
    };
    if (!anchors.front() || !bound(anchors.front())) {
        return 0;
    }
    if (!anchors.back() || !bound(anchors.back())) {
        return 1;
    }
    if (*anchors.front() != *anchors.back()) {
        return *anchors.front() == header.target ? 1 : 0;
    }
    return static_cast<std::size_t>(header.target.generation % 2);
}

/// A prepared fresh tail may be truncated only above an intact exact stable base.
[[nodiscard]] Result<RootSet> checked_intent_base(const NativeFile& main, const Anchors& anchors,
                                                  const Anchor& base) {
    if (!anchors.front() || !anchors.back()) {
        return page_error(ErrorCode::corruption, "paged tail intent stable base anchors disagree");
    }
    const Anchor* peer = nullptr;
    if (*anchors.front() != base || *anchors.back() != base) {
        const auto slot = static_cast<std::size_t>(base.generation % 2);
        if (*anchors[slot] != base || !possible_previous_anchor(base, *anchors[1 - slot])) {
            return page_error(ErrorCode::corruption, "paged tail intent stable base anchors disagree");
        }
        peer = &*anchors[1 - slot];
    }
    auto roots = read_main_boundary(main, base);
    if (!roots) {
        return roots;
    }
    if ((peer && *peer != previous_anchor(base, *roots)) || roots->credit_count != 0 ||
        uses_allocation_ledgers(*roots)) {
        return page_error(ErrorCode::corruption,
                          "paged tail intent differs from the base allocation authority");
    }
    if (auto checked = verify_previous_root_page(main, base, *roots); !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    return roots;
}

/// A deferred prefix preserves the original base pages throughout every home transfer.
struct DeferredCheckpointBase {
    Anchor anchor;
    std::optional<Anchor> predecessor;
};

[[nodiscard]] DeferredCheckpointBase deferred_checkpoint_base(const Anchor& base,
                                                              const RootSet& roots) noexcept {
    const auto predecessor =
        base.mode == AnchorMode::alternating ? std::optional{previous_anchor(base, roots)} : std::nullopt;
    return {base, predecessor};
}

/// Each attempt keeps an exact base or latest anchor in the slot it does not overwrite first.
[[nodiscard]] Result<std::size_t>
deferred_first_slot(const Anchors& anchors, const DeferredCheckpointBase& base, const Anchor& target) {
    const auto base_slot = static_cast<std::size_t>(base.anchor.generation % 2);
    for (const auto& peer : anchors) {
        if (peer && *peer != base.anchor && *peer != target && peer != base.predecessor) {
            return page_error(ErrorCode::corruption, "deferred paged WAL and main anchors disagree");
        }
    }
    if (anchors[base_slot] == base.anchor) {
        return 1 - base_slot;
    }
    if (anchors.front() == target) {
        return 1;
    }
    if (anchors.back() == target) {
        return 0;
    }
    return page_error(ErrorCode::corruption, "deferred paged WAL has no exact surviving anchor");
}

/// A durable COW marker may repair only the slot opposite its independently preserved base.
[[nodiscard]] Result<RootSet> checked_cow_base(const NativeFile& main, const Anchors& anchors,
                                               const WalHeader& header) {
    const auto slot = static_cast<std::size_t>(header.base.generation % 2);
    if (!anchors[slot] || *anchors[slot] != header.base) {
        return page_error(ErrorCode::corruption, "paged COW intent has no exact surviving base anchor");
    }
    const auto& peer = anchors[1 - slot];
    const auto historical = peer && *peer != header.base && *peer != header.target;
    if (historical && !possible_previous_anchor(header.base, *peer)) {
        return page_error(ErrorCode::corruption, "paged COW intent and main anchors disagree");
    }
    auto roots = read_main_boundary(main, header.base);
    if (!roots) {
        return roots;
    }
    if ((historical && *peer != previous_anchor(header.base, *roots)) || roots->credit_count != 0 ||
        uses_allocation_ledgers(*roots)) {
        return page_error(ErrorCode::corruption, "paged COW intent differs from the base authority");
    }
    if (auto checked = verify_previous_root_page(main, header.base, *roots); !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    return roots;
}

struct TailDigest {
    std::uint32_t ordered_crc{};
    bool admissible_roles = true;
};

/// The only root frame in the admitted intent is its final fresh image.
[[nodiscard]] bool intent_page_role(const PageHeader& page, const Anchor& target) noexcept {
    return page.kind != PageKind::reserve && (page.kind == PageKind::root_set) == (page.ref == target.root);
}

/// Check the actual reached image and accumulate the virtual complete frame without copying it.
[[nodiscard]] Result<void> check_tail_image(const WalHeader& header, std::uint64_t ordinal,
                                            std::span<const std::byte, kPageBytes> image,
                                            std::uint32_t& digest) {
    const PageRef ref{header.base.high_water + ordinal + 1, header.target.generation};
    const auto page = decode_main_page(header.target, ref, image);
    if (!page) {
        return std::unexpected(page.error());
    }
    if (!intent_page_role(*page, header.target)) {
        return page_error(ErrorCode::corruption, "paged tail intent contains an inadmissible page role");
    }
    digest = append_checked_wal_frame_crc(digest, encode_checked_wal_prefix(image, ref));
    return {};
}

/// Transfer the validated immutable source directly to its complete fresh home tail.
template <CommitImageRead Read, CommitImageWindow Window>
[[nodiscard]] Result<void> apply_tail_intent(NativeFile& main, const WalHeader& header,
                                             const WalHeaderImage& prepared_header, std::uint32_t expected,
                                             const Read& read, const Window& window, std::size_t frames) {
    auto digest = detail::storage_crc32c(prepared_header);
    const auto visit = [&](std::uint64_t first, CommitWindow pages) -> Result<void> {
        for (std::size_t index = 0; index < pages.images.size(); ++index) {
            if (auto checked = check_tail_image(header, first + index, pages.images[index], digest);
                !checked) {
                return checked;
            }
        }
        const auto offset = page_offset(header.base.high_water + first + 1);
        if (!offset) {
            return std::unexpected(offset.error());
        }
        return main.write(*offset, std::as_bytes(pages.images));
    };
    const auto recover = [&](std::uint64_t first, std::size_t count) -> Result<void> {
        if (count != 1) {
            PageImage scratch;
            for (std::size_t index = 0; index < count; ++index) {
                const auto ordinal = first + index;
                auto image = read(ordinal, scratch);
                if (!image) {
                    return std::unexpected(std::move(image.error()));
                }
                if (auto checked = check_tail_image(header, ordinal, *image, digest); !checked) {
                    return checked;
                }
                const auto offset = page_offset(header.base.high_water + ordinal + 1);
                if (!offset) {
                    return std::unexpected(offset.error());
                }
                if (auto written = main.write(*offset, *image); !written) {
                    return written;
                }
            }
        }
        return {};
    };
    if (auto applied = visit_commit_image_windows(window, 0, header.frame_count, frames, visit, recover);
        !applied) {
        return applied;
    }
    if (digest != expected) {
        return page_error(ErrorCode::corruption, "paged tail intent source changed during transfer");
    }
    return {};
}

/// Verify reached stored pages. Only the provisional COW profile admits an explicit false content proof.
/// Transfer errors retain their own diagnostics, including an unexpected EOF after extent admission.
[[nodiscard]] Result<bool> verify_intent_tail(const NativeFile& main, const WalHeader& header,
                                              std::uint32_t expected) {
    const auto prepared = encode_wal_header(header);
    if (!prepared) {
        return std::unexpected(prepared.error());
    }
    auto digest = detail::storage_crc32c(*prepared);
    std::array<PageImage, kCommitFrames> scratch;
    for (std::uint64_t first = 0; first < header.frame_count;) {
        const auto count =
            static_cast<std::size_t>(std::min<std::uint64_t>(header.frame_count - first, scratch.size()));
        const auto offset = page_offset(header.base.high_water + first + 1);
        if (!offset) {
            return std::unexpected(offset.error());
        }
        auto pages = std::span{scratch}.first(count);
        if (auto read = main.read(*offset, std::as_writable_bytes(pages)); !read) {
            return std::unexpected(std::move(read.error()));
        }
        for (std::size_t index = 0; index < count; ++index) {
            if (auto checked = check_tail_image(header, first + index, pages[index], digest); !checked) {
                if (header.cow_intent()) {
                    return false;
                }
                return std::unexpected(std::move(checked.error()));
            }
        }
        first += count;
    }
    if (digest != expected) {
        if (header.cow_intent()) {
            return false;
        }
        return page_error(ErrorCode::corruption, "paged tail intent data differs from its sealed digest");
    }
    return true;
}

/// Inspect ordered frame destinations and record reused and newly reserved addresses.
template <bool ComputeIntent, CommitImageRead Read, CommitImageWindow Window>
[[nodiscard]] Result<WalFrameLocations> locate_commit_frames(const WalHeader& header, const Read& read,
                                                             const Window& window, std::size_t frames,
                                                             TailDigest& digest) {
    WalFrameLocations locations{};
    std::uint64_t previous = 0;
    auto covered_tail = header.base.high_water;
    const auto inspect = [&](std::span<const std::byte, kPageBytes> image) -> Result<void> {
        const auto page = decode_page(image);
        if (!page || page->identity != header.target.identity ||
            page->ref.birth != header.target.generation || page->ref.id <= previous ||
            page->ref.id > header.target.high_water) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid or unordered paged commit image"});
        }
        const auto id = page->ref.id;
        previous = id;
        if constexpr (ComputeIntent) {
            digest.admissible_roles = digest.admissible_roles && intent_page_role(*page, header.target);
            digest.ordered_crc =
                append_checked_wal_frame_crc(digest.ordered_crc, encode_checked_wal_prefix(image, page->ref));
        } else if (header.deferred_home()) {
            digest.admissible_roles = digest.admissible_roles && intent_page_role(*page, header.target);
        }
        const auto reserve = page->kind == PageKind::reserve;
        if (id <= header.base.high_water) {
            if (locations.reused_count == locations.reused_ids.size()) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "invalid paged reused commit image"});
            }
            locations.reused_ids[locations.reused_count++] = id;
            if (reserve) {
                locations.reclaimed_ids[locations.reclaimed_count++] = id;
            }
        } else {
            if (id != covered_tail + 1) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "paged commit leaves a gap in its tail"});
            }
            covered_tail = id;
            if (reserve) {
                if (locations.reserve_count == locations.reserve_ids.size()) {
                    return std::unexpected(
                        Error{ErrorCode::limit, "paged commit exceeds the reserved credit limit"});
                }
                locations.reserve_ids[locations.reserve_count++] = id;
            }
        }
        return {};
    };
    const auto visit = [&](std::uint64_t, CommitWindow window_pages) -> Result<void> {
        for (const auto& image : window_pages.images) {
            if (auto checked = inspect(image); !checked) {
                return checked;
            }
        }
        return {};
    };
    const auto recover = [&](std::uint64_t first, std::size_t count) -> Result<void> {
        if (count != 1) {
            PageImage scratch;
            for (std::size_t index = 0; index < count; ++index) {
                auto image = read(first + index, scratch);
                if (!image) {
                    return std::unexpected(std::move(image.error()));
                }
                if (auto checked = inspect(*image); !checked) {
                    return checked;
                }
            }
        }
        return {};
    };
    if (auto checked = visit_commit_image_windows(window, 0, header.frame_count, frames, visit, recover);
        !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    if (covered_tail != header.target.high_water) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "paged commit does not cover its tail"});
    }
    return locations;
}

/// Select compact framing only on the exact immutable resident image set already admitted above.
void prepare_compact_wal(WalHeader& header, WalFrameLocations& locations,
                         std::span<const PageImage> images) noexcept {
    if (header.target.mode != AnchorMode::alternating || images.size() < 2 ||
        images.size() > kCompactWalMaxFrames || images.size() != header.frame_count) {
        return;
    }
    std::array<std::uint64_t, kCompactWalMaxFrames + 1> offsets{};
    auto offset = static_cast<std::uint64_t>(kWalHeaderBytes);
    offsets.front() = offset;
    for (std::size_t index = 0; index < images.size(); ++index) {
        const auto stored = compact_wal_frame_extent(std::span{images[index]}.first<kPageHeaderBytes>());
        if (!stored) {
            return;
        }
        offset += *stored;
        offsets[index + 1] = offset;
    }
    const auto compact_bytes = offset - kWalHeaderBytes;
    if (compact_bytes <= images.size() * kWalFrameBytes - kCompactWalMinimumSaving) {
        header.compact_frame_bytes = compact_bytes;
        locations.compact_offsets = offsets;
    }
}

/// Transfer canonical WAL prefixes and their immutable pages in bounded ordered windows.
template <bool Compact, CommitImageWindow Window>
[[nodiscard]] Result<std::uint32_t>
write_commit_frames(NativeFile& wal, const WalHeader& header, const WalFrameLocations& locations,
                    const WalHeaderImage& log_header, const Window& window, std::size_t frames) {
    // A wide preflight can still decline intent on a page role. Cap redo independently
    // before borrowing either its prefix array or its two native slices per frame.
    frames = std::min(frames, kLargeStagedCommitFrames);
    std::array<WalFramePrefix, kLargeStagedCommitFrames> prefixes;
    std::array<std::span<const std::byte>, 2 * kLargeStagedCommitFrames> slices;
    auto ordered_crc = detail::storage_crc32c(log_header);
    auto offset = locations.record_offset + kWalHeaderBytes;
    const auto visit = [&](std::uint64_t first, CommitWindow window_pages) -> Result<void> {
        const auto images = window_pages.images;
        const auto count = images.size();
        const auto encode = window_pages.resident ? encode_checked_wal_prefix : encode_prepared_wal_prefix;
        for (std::size_t index = 0; index < count; ++index) {
            const auto& image = images[index];
            const PageRef ref{wal_frame_id(header, locations, first + index), header.target.generation};
            prefixes[index] = encode(image, ref);
            slices[2 * index] = prefixes[index];
            if constexpr (Compact) {
                const auto ordinal = first + index;
                const auto stored =
                    locations.compact_offsets[ordinal + 1] - locations.compact_offsets[ordinal];
                slices[2 * index + 1] =
                    std::span{image}.first(static_cast<std::size_t>(stored - kWalFramePrefixBytes));
            } else {
                slices[2 * index + 1] = image;
            }
            ordered_crc = append_checked_wal_frame_crc(ordered_crc, prefixes[index]);
        }
        if (auto written = wal.write_slices(offset, std::span{slices}.first(2 * count)); !written) {
            return std::unexpected(std::move(written.error()));
        }
        // The admitted WAL extent includes every complete window and the footer.
        if constexpr (Compact) {
            offset = locations.record_offset + locations.compact_offsets[first + count];
        } else {
            offset += count * kWalFrameBytes;
        }
        return {};
    };
    const auto recover = [](std::uint64_t, std::size_t) -> Result<void> { return {}; };
    if (auto written = visit_commit_image_windows(window, 0, header.frame_count, frames, visit, recover);
        !written) {
        return std::unexpected(std::move(written.error()));
    }
    return ordered_crc;
}

/// Write live after-images in physical ID order without spanning an omitted address.
[[nodiscard]] Result<void> apply_commit_frames(NativeFile& main, const WalHeader& header,
                                               const WalFrameLocations& locations,
                                               std::span<const PageImage> images) {
    for (std::size_t first = 0; first < images.size();) {
        const auto id = wal_frame_id(header, locations, first);
        const auto offset = page_offset(id);
        if (!offset) {
            return std::unexpected(offset.error());
        }
        // Only a reused prefix can contain gaps. The admitted fresh tail is consecutive by construction.
        const auto available = std::min(kResidentWritePages, images.size() - first);
        auto count = available;
        if (first < locations.reused_count) {
            count = 1;
            while (count < available && wal_frame_id(header, locations, first + count) == id + count) {
                ++count;
            }
        }
        if (auto written = main.write(*offset, std::as_bytes(images.subspan(first, count))); !written) {
            return written;
        }
        first += count;
    }
    return {};
}

/// Acquire the WAL if needed, then synchronize the handle and its parent.
[[nodiscard]] Result<void> bind_wal(NativeFile& wal, const std::filesystem::path& path, bool already_open) {
    if (!already_open) {
        const auto opened = wal.open(path);
        if (!opened) {
            return std::unexpected(opened.error());
        }
        if (!*opened) {
            return std::unexpected(Error{ErrorCode::conflict, "paged WAL appeared during open"});
        }
        if (auto locked = wal.lock(); !locked) {
            return locked;
        }
    }
    if (auto synced = wal.sync(); !synced) {
        return synced;
    }
    return vfs::detail::sync_parent(path);
}

/// Inspect directory entries without reopening aliases of an already locked source.
[[nodiscard]] Result<void> require_absent_backup_name(const std::filesystem::path& path) {
    std::error_code failure;
    const auto status = std::filesystem::symlink_status(path, failure);
    if (status.type() == std::filesystem::file_type::not_found) {
        return {};
    }
    if (failure) {
        return page_error(ErrorCode::io, "cannot inspect paged backup destination");
    }
    return page_error(ErrorCode::conflict, "paged backup destination already exists");
}

/// Fixed scratch holds the whole transfer window or two independent verification halves.
[[nodiscard]] Result<void> copy_verified_extent(const NativeFile& source, NativeFile& target,
                                                std::uint64_t extent) {
    constexpr std::size_t window = 256 * 1024;
    auto scratch = std::make_unique_for_overwrite<std::array<std::byte, window>>();
    auto bytes = std::span{*scratch};
    for (std::uint64_t offset = 0; offset < extent;) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(extent - offset, window));
        if (auto read = source.read(offset, bytes.first(count)); !read) {
            return read;
        }
        if (auto written = target.write(offset, bytes.first(count)); !written) {
            return written;
        }
        offset += count;
    }
    if (auto synced = target.sync(); !synced) {
        return synced;
    }
    const auto physical = target.size();
    if (!physical) {
        return std::unexpected(physical.error());
    }
    if (*physical != extent) {
        return page_error(ErrorCode::io, "paged backup size differs after synchronization");
    }
    constexpr auto half = window / 2;
    for (std::uint64_t offset = 0; offset < extent;) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(extent - offset, half));
        auto original = bytes.first(count);
        auto copied = bytes.subspan(half, count);
        if (auto read = source.read(offset, original); !read) {
            return read;
        }
        if (auto read = target.read(offset, copied); !read) {
            return read;
        }
        if (!std::ranges::equal(original, copied)) {
            return page_error(ErrorCode::io, "paged backup bytes differ after synchronization");
        }
        offset += count;
    }
    return {};
}

/// Ordered owner-local evidence of completed, synchronized native releases. Never allocation authority.
class ReleasedRanges {
  public:
    struct Run {
        std::uint64_t first;
        std::uint64_t end;
    };

    /// The census already emits sorted maximal gaps below its bounded high water.
    void remember(std::uint64_t first, std::uint64_t end) noexcept {
        if (count_ < runs_.size()) {
            runs_[count_++] = {first, end};
        }
    }

    [[nodiscard]] std::span<const Run> ranges() const noexcept {
        return std::span{runs_}.first(count_);
    }

    /// Each old image, including a new Reserve, must be absent from the retained native receipts.
    [[nodiscard]] bool rewritten(std::span<const std::uint64_t> ids) const noexcept {
        const auto runs = ranges();
        for (const auto id : ids) {
            const auto next = std::ranges::upper_bound(runs, id, {}, &Run::end);
            if (next != runs.end() && next->first <= id) {
                return true;
            }
        }
        return false;
    }

  private:
    // One fixed page of coordinates per enabled owner, independent of the file's fragmentation.
    std::array<Run, kPageBytes / sizeof(Run)> runs_{};
    std::size_t count_ = 0;
};

} // namespace

struct StagedPageImages::Impl {
    Impl(std::unique_ptr<NativeFile> owner, std::uint64_t max_pages) noexcept
        : file(std::move(owner)), capacity(max_pages) {}

    std::unique_ptr<NativeFile> file;
    std::uint64_t capacity;

    /// Settle the prior initialized tail before releasing any of its ownership.
    [[nodiscard]] Result<void> promote_tail() {
        if (resident_pages == 0) {
            return {};
        }
        const auto pages = std::span<const PageImage>{*resident_tail}.first(resident_pages);
        if (auto written = file->write(disk_pages * kPageBytes, std::as_bytes(pages)); !written) {
            return written;
        }
        disk_pages += resident_pages;
        resident_pages = 0;
        return {};
    }

    /// All source reads and writes have completed. Keep only the transfer wrapper alive until
    /// the synchronous commit returns, so its original bounded window cannot dangle.
    void release_payload() noexcept {
        file.reset();
        resident_tail.reset();
        prefix.reset();
        disk_pages = 0;
        resident_pages = 0;
    }

    std::uint64_t disk_pages = 0;
    std::unique_ptr<std::array<PageImage, kResidentTailPages>> resident_tail;
    std::size_t resident_pages = 0;
    std::unique_ptr<PageImage> prefix;
    std::array<PageImage, kCommitFrames> transfer;
};

StagedPageImages::StagedPageImages(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

StagedPageImages::StagedPageImages(StagedPageImages&&) noexcept = default;
StagedPageImages& StagedPageImages::operator=(StagedPageImages&&) noexcept = default;
StagedPageImages::~StagedPageImages() = default;

Result<StagedPageImages> StagedPageImages::create(std::uint64_t max_pages) try {
    if (max_pages == 0 || max_pages > kMaxWalFrames) {
        return page_error(ErrorCode::limit, "invalid private staged page limit");
    }
    auto file = vfs::detail::open_private_scratch_file();
    if (!file) {
        return std::unexpected(std::move(file.error()));
    }
    return StagedPageImages{std::make_unique<Impl>(std::move(*file), max_pages)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

std::uint64_t StagedPageImages::size() const noexcept {
    return impl_ ? impl_->disk_pages + impl_->resident_pages +
                       static_cast<std::uint64_t>(impl_->prefix != nullptr)
                 : 0;
}

void StagedPageImages::try_buffer_appends() noexcept {
    if (impl_ && !impl_->resident_tail) {
        try {
            impl_->resident_tail =
                std::make_unique_for_overwrite<std::array<PageImage, kResidentTailPages>>();
        } catch (const std::bad_alloc&) {
            // Optional resident space does not change the ordinary append contract.
        }
    }
}

Result<void> StagedPageImages::append(const PageImage& image) {
    return append(std::span<const PageImage>{&image, 1});
}

Result<void> StagedPageImages::append(std::span<const PageImage> images) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "staged page owner is closed");
    }
    if (images.size() > impl_->capacity - size()) {
        return page_error(ErrorCode::limit, "staged page quota is full");
    }
    static_assert(kMaxWalFrames <= std::numeric_limits<std::size_t>::max() / kPageBytes);
    if (impl_->resident_tail) {
        if (images.size() > kResidentTailPages - impl_->resident_pages) {
            if (auto promoted = impl_->promote_tail(); !promoted) {
                return promoted;
            }
        }
        if (images.size() <= kResidentTailPages) {
            auto destination = std::span{*impl_->resident_tail}.subspan(impl_->resident_pages, images.size());
            std::ranges::copy(images, destination.begin());
            impl_->resident_pages += images.size();
            return {};
        }
    }
    if (auto written = impl_->file->write(impl_->disk_pages * kPageBytes, std::as_bytes(images)); !written) {
        return written;
    }
    impl_->disk_pages += images.size();
    return {};
} catch (const std::bad_alloc&) {

    // The admitted transfer only allocates while reporting an I/O failure.
    return std::unexpected(Error{ErrorCode::io, {}});
}

Result<void> StagedPageImages::prepend(const PageImage& image) try {
    if (!impl_) {
        return page_error(ErrorCode::closed, "staged page owner is closed");
    }
    if (impl_->prefix) {
        return page_error(ErrorCode::invalid_argument, "staged page prefix already exists");
    }
    if (size() == impl_->capacity) {
        return page_error(ErrorCode::limit, "staged page quota is full");
    }
    impl_->prefix = std::make_unique<PageImage>(image);
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<void> StagedPageImages::read(std::uint64_t ordinal, std::span<std::byte> bytes) const {
    if (!impl_) {
        return page_error(ErrorCode::closed, "staged page owner is closed");
    }
    const auto count = size();
    if (bytes.size() % kPageBytes != 0 || ordinal > count || bytes.size() / kPageBytes > count - ordinal) {
        return page_error(ErrorCode::corruption, "staged page read exceeds its committed extent");
    }
    if (impl_->prefix && !bytes.empty()) {
        if (ordinal == 0) {
            std::ranges::copy(*impl_->prefix, bytes.begin());
            bytes = bytes.subspan(kPageBytes);
        } else {
            --ordinal;
        }
    }
    if (ordinal < impl_->disk_pages && !bytes.empty()) {
        const auto disk_count = static_cast<std::size_t>(
            std::min<std::uint64_t>(impl_->disk_pages - ordinal, bytes.size() / kPageBytes));
        const auto disk = bytes.first(disk_count * kPageBytes);
        if (auto loaded = impl_->file->read(ordinal * kPageBytes, disk); !loaded) {
            return loaded;
        }
        bytes = bytes.subspan(disk.size());
        ordinal += disk_count;
    }
    if (!bytes.empty()) {
        assert(impl_->resident_tail && ordinal >= impl_->disk_pages);
        const auto resident = std::span<const PageImage>{*impl_->resident_tail}.first(impl_->resident_pages);
        const auto first = static_cast<std::size_t>(ordinal - impl_->disk_pages);
        const auto suffix = resident.subspan(first, bytes.size() / kPageBytes);
        std::ranges::copy(std::as_bytes(suffix), bytes.begin());
    }
    return {};
}

std::span<const PageImage> StagedPageImages::resident_window(std::uint64_t ordinal,
                                                             std::size_t count) const noexcept {
    if (!impl_ || count == 0 || ordinal > size() || count > size() - ordinal) {
        return {};
    }
    if (impl_->prefix) {
        if (ordinal == 0) {
            return count == 1 ? std::span<const PageImage>{impl_->prefix.get(), 1}
                              : std::span<const PageImage>{};
        }
        --ordinal;
    }
    if (!impl_->resident_tail || ordinal < impl_->disk_pages) {
        return {};
    }
    const auto first = static_cast<std::size_t>(ordinal - impl_->disk_pages);
    return std::span<const PageImage>{*impl_->resident_tail}
        .first(impl_->resident_pages)
        .subspan(first, count);
}

struct PagePin::Budget {
    std::atomic_size_t active{0};
};

/// Retain an immutable page image and charge one shared pin credit.
PagePin::PagePin(std::shared_ptr<const PageImage> image, std::shared_ptr<Budget> budget) noexcept
    : image_(std::move(image)), budget_(std::move(budget)) {
    budget_->active.fetch_add(1, std::memory_order_relaxed);
}

/// Return the current credit before taking the incoming image and budget.
PagePin& PagePin::operator=(PagePin&& other) noexcept {
    if (this != &other) {
        release();
        image_ = std::move(other.image_);
        budget_ = std::move(other.budget_);
    }
    return *this;
}

/// Release the pin credit when its owning handle is destroyed.
PagePin::~PagePin() {
    release();
}

/// Drop the image and return one pin credit to the shared budget.
void PagePin::release() noexcept {
    if (const auto budget = std::move(budget_)) {
        image_.reset();
        budget->active.fetch_sub(1, std::memory_order_relaxed);
    }
}

/// Borrow immutable bytes while this pin retains its image owner.
std::span<const std::byte> PagePin::bytes() const& noexcept {
    return image_ ? std::span<const std::byte>{*image_} : std::span<const std::byte>{};
}

struct File::Impl {
    struct CacheEntry {
        PageRef ref;
        PageKind kind;
        std::shared_ptr<const PageImage> image;
    };

    struct RefLess {
        /// Order cache keys by page ID and then by birth.
        bool operator()(PageRef left, PageRef right) const noexcept {
            return std::pair{left.id, left.birth} < std::pair{right.id, right.birth};
        }
    };

    using Cache = std::list<CacheEntry>;

    NativeFile main;
    NativeFile wal;
    std::optional<CommitMetrics> last_commit;
    Anchor current;
    RootSet roots;
    Limits limits;
    // Writer-owned hint only. Reopen starts at zero and every attempt proves both roots anew.
    std::uint64_t last_release_generation = 0;
    // Writer-only receipts start empty on every locked acquisition. No authority survives reopen.
    std::unique_ptr<ReleasedRanges> released_ranges;
    bool poisoned = false;
    // A checked existing empty sidecar has no write authority until its locked file is synchronized.
    bool pending_empty_wal_sync = false;
    // The writer owns every complete prefix after WAL synchronization and home transfer.
    // Deferred home records additionally retain their initial stable boundary until checkpoint.
    std::size_t retained_wal_records = 0;
    std::uint64_t retained_wal_bytes = 0;
    std::uint64_t retained_wal_logical_bytes = 0;
    // Also set upon acknowledgement of one fully installed fallback record.
    bool retirement_pending = false;
    std::optional<DeferredCheckpointBase> deferred_base;
    // A verified, unreadable predecessor may be undergoing physical replacement.
    // Publish and clear only while the caller owns the exclusive read gate.
    PageRef transport_retired{};
    std::unique_ptr<EpochRegistry> epochs;
    std::shared_ptr<const RootEpoch> current_epoch;
    Cache cache;
    std::map<PageRef, Cache::iterator, RefLess> cache_index;
    std::shared_ptr<PagePin::Budget> pin_budget;
    TableReachabilityCache reachability_cache;

    [[nodiscard]] bool reclamation_participants_clear() const noexcept {
        if (pin_budget && pin_budget->active.load(std::memory_order_relaxed) != 0) {
            return false;
        }
        const auto floor = epochs ? epochs->oldest_live_generation() : std::nullopt;
        return !floor || *floor == current.generation;
    }

    /// Registration and acquisition are serialized. Concurrent release can only make reuse eligible.
    [[nodiscard]] std::optional<PageRef> reusable_root_destination() const noexcept {
        const auto previous = roots.previous_root;
        if (poisoned || previous.is_null() ||
            current.generation == std::numeric_limits<std::uint64_t>::max() ||
            (pin_budget && pin_budget->active.load(std::memory_order_relaxed) != 0)) {
            return std::nullopt;
        }
        if (epochs) {
            const auto floor = epochs->oldest_live_generation();
            if (floor && *floor <= previous.birth) {
                return std::nullopt;
            }
        }
        return PageRef{previous.id, current.generation + 1};
    }

    /// Use ordered cache metadata only beyond the bounded linear capacity.
    [[nodiscard]] bool indexed_cache() const noexcept {
        return limits.cache_frames > kSmallCacheFrames;
    }

    /// Find the exact page and birth through the list or ordered index.
    [[nodiscard]] Cache::iterator cached(PageRef ref) {
        if (!indexed_cache()) {
            return std::ranges::find(cache, ref, &CacheEntry::ref);
        }
        const auto found = cache_index.find(ref);
        return found == cache_index.end() ? cache.end() : found->second;
    }

    /// Install the new entry and index before removing the chosen victim.
    void insert_cached(CacheEntry entry, Cache::iterator victim) {
        cache.push_back(std::move(entry));
        if (indexed_cache()) {
            try {
                cache_index.emplace(cache.back().ref, std::prev(cache.end()));
            } catch (const std::bad_alloc&) {
                cache.pop_back();
                throw;
            }
        }
        if (victim != cache.end()) {
            if (indexed_cache()) {
                cache_index.erase(victim->ref);
            }
            cache.erase(victim);
        }
    }

    /// Detach all cache entries for overwritten IDs while preserving issued pins.
    void unpublish_reused(std::span<const std::uint64_t> ids) noexcept {
        if (ids.empty()) {
            return;
        }
        if (!indexed_cache()) {
            cache.remove_if([&](const auto& entry) { return std::ranges::binary_search(ids, entry.ref.id); });
            return;
        }
        for (const auto id : ids) {
            auto resident = cache_index.lower_bound(PageRef{id, 0});
            while (resident != cache_index.end() && resident->first.id == id) {
                const auto position = resident->second;
                resident = cache_index.erase(resident);
                cache.erase(position);
            }
        }
    }

    /// Ephemeral evidence from a complete checked census of this exclusive file owner.
    struct ReclamationSelection {
        const Impl* owner;
        Anchor base;
        RootSet roots;
        std::span<const std::uint64_t> selected;

        [[nodiscard]] bool matches(const Impl& file, const Anchor& anchor, const RootSet& actual,
                                   std::span<const std::uint64_t> reclaimed) const noexcept {
            return owner == &file && base == anchor && roots.generation == actual.generation &&
                   roots.high_water == actual.high_water && roots.catalog == actual.catalog &&
                   roots.reusable == actual.reusable && roots.retirement == actual.retirement &&
                   roots.credits == actual.credits && roots.credit_count == actual.credit_count &&
                   roots.previous_root == actual.previous_root &&
                   roots.previous_high_water == actual.previous_high_water &&
                   roots.previous_mode == actual.previous_mode && std::ranges::equal(selected, reclaimed);
        }
    };

    /// Submit an immutable resident image sequence, with census evidence only from maintenance itself.
    [[nodiscard]] Result<void> commit_resident(const Anchor& target, std::span<const PageImage> images,
                                               std::unique_lock<std::shared_mutex>* read_gate,
                                               const ReclamationSelection* selection = nullptr);

    /// Validate and write ordered memory-backed or scratch-backed images through one WAL contract.
    template <CommitImageRead Read, CommitImageWindow Window>
    [[nodiscard]] Result<void>
    commit_source(const Anchor& target, std::uint64_t image_count, const Read& read, const Window& window,
                  std::span<const PageImage> live_images, std::size_t window_frames,
                  std::unique_lock<std::shared_mutex>* read_gate, std::span<std::byte> replay_scratch = {},
                  const ReclamationSelection* selection = nullptr, StagedPageImages* consuming = nullptr);

    /// Retire the durable installed prefix before reusing its bytes. Failure cannot publish a new target.
    [[nodiscard]] Result<void> retire_prefix(std::unique_lock<std::shared_mutex>* read_gate = nullptr) {
        if (retained_wal_records == 0 && !retirement_pending) {
            return {};
        }
        retirement_pending = true;
        if (deferred_base) {
            const auto anchors = read_anchors(main);
            if (!anchors) {
                return std::unexpected(anchors.error());
            }
            const auto first = deferred_first_slot(*anchors, *deferred_base, current);
            if (!first) {
                return std::unexpected(first.error());
            }
            const auto encoded = encode_anchor(current);
            if (!encoded) {
                return std::unexpected(encoded.error());
            }
            const auto parity = static_cast<std::size_t>(current.generation % 2);
            const bool single = current.generation - deferred_base->anchor.generation == 1 &&
                                *first == parity && (*anchors)[1 - parity] == deferred_base->anchor;
            if (auto installed = install_anchors(
                    *encoded, *first, single ? AnchorMode::alternating : AnchorMode::mirrored, false);
                !installed) {
                return installed;
            }
            deferred_base.reset();
        }
        // Home is durable. Readers consult neither the sidecar nor this writer's retry counters.
        if (read_gate) {
            read_gate->unlock();
        }
        if (auto cleared = wal.resize(0); !cleared) {
            return cleared;
        }
        if (auto synced = wal.sync(); !synced) {
            return synced;
        }
        retained_wal_bytes = 0;
        retained_wal_logical_bytes = 0;
        retained_wal_records = 0;
        retirement_pending = false;
        return {};
    }

    /// Settle the durable retirement boundary after main installation or rollback synchronization.
    [[nodiscard]] Result<void> retire_wal() {
        if (auto cleared = wal.resize(0); !cleared) {
            return cleared;
        }
        return wal.sync();
    }

    /// Install and synchronize the admitted anchors, optionally retiring the WAL.
    [[nodiscard]] Result<void> install_anchors(const PageImage& anchor_bytes, std::size_t first_slot,
                                               AnchorMode installation, bool retire = true) {
        const std::array slots{first_slot, 1 - first_slot};
        const auto copies = installation == AnchorMode::mirrored ? std::size_t{2} : std::size_t{1};
        for (const auto slot : std::span{slots}.first(copies)) {
            if (auto written = main.write(slot * kPageBytes, anchor_bytes); !written) {
                return written;
            }
            if (auto synced = main.sync(); !synced) {
                return synced;
            }
        }
        return retire ? retire_wal() : Result<void>{};
    }

    /// Apply redo and synchronize the admitted anchors, optionally retiring the WAL.
    [[nodiscard]] Result<void> install_physical(const WalHeader& header, const WalFrameLocations& locations,
                                                const PageImage& anchor_bytes, std::size_t first_slot,
                                                AnchorMode installation,
                                                std::span<const PageImage> live_images = {},
                                                std::span<std::byte> replay_scratch = {},
                                                bool retire = true) {
        auto applied = live_images.empty() ? apply_wal_frames(main, wal, header, locations, replay_scratch)
                                           : apply_commit_frames(main, header, locations, live_images);
        if (!applied) {
            return applied;
        }
        return install_anchors(anchor_bytes, first_slot, installation, retire);
    }

    /// Install a fresh tail through the checked metadata owner. Only the sealed mode adds two barriers.
    template <CommitImageRead Read, CommitImageWindow Window>
    [[nodiscard]] Result<void>
    install_tail_intent(const WalHeader& header, const WalHeaderImage& prepared_header,
                        const WalFooterImage& prepared_footer, const TailCommitSealImage& seal,
                        std::uint32_t expected_digest, const PageImage& anchor_bytes, const Read& read,
                        const Window& window, std::size_t window_frames, bool retire,
                        StagedPageImages* consuming) {
        if (auto cleared = wal.resize(0); !cleared) {
            return cleared;
        }
        if (auto written = wal.write(0, prepared_header); !written) {
            return written;
        }
        if (auto written = wal.write(kWalHeaderBytes, prepared_footer); !written) {
            return written;
        }
        if (!header.cow_intent()) {
            if (auto padded = wal.resize(kTailIntentPreparedBytes); !padded) {
                return padded;
            }
        }
        if (auto synced = wal.sync(); !synced) {
            return synced;
        }
        if (auto applied = apply_tail_intent(main, header, prepared_header, expected_digest, read, window,
                                             window_frames);
            !applied) {
            return applied;
        }
        // Every source callback has completed and the complete ordered digest matched. Only
        // the fresh home extent, marker and independent anchor bytes are needed from here.
        if (consuming) {
            consuming->impl_->release_payload();
        }
        const auto expected = main_extent(header.target.high_water);
        const auto actual = main.size();
        if (!actual) {
            return std::unexpected(actual.error());
        }
        if (!expected || *actual != *expected) {
            return page_error(ErrorCode::corruption, "paged tail intent home extent differs from its target");
        }
        if (!header.cow_intent()) {
            if (auto synced = main.sync(); !synced) {
                return synced;
            }
            if (auto written = wal.write(kTailIntentPreparedBytes, seal); !written) {
                return written;
            }
            if (auto synced = wal.sync(); !synced) {
                return synced;
            }
        }
        // The synchronized marker retains its ordinary recovery authority throughout the home barriers.
        // Retirement may follow acknowledgement only when all required home synchronization succeeds.
        return install_anchors(anchor_bytes, static_cast<std::size_t>(header.target.generation % 2),
                               header.target.mode, retire);
    }

    /// Install the already durable target under exclusive file access.
    void adopt(const Anchor& target, const RootSet& target_roots, const WalFrameLocations& locations,
               std::shared_ptr<const RootEpoch> target_epoch = {}) noexcept {
        // Unpublish the old addresses from the cache without changing issued pins.
        // A fresh append cannot modify a synchronized historical hole. Every older destination,
        // even a credit image, is in the checked reuse list before a successor can be published.
        if (released_ranges &&
            (target.identity != current.identity || target.generation <= current.generation ||
             target.generation - current.generation != 1 || target.high_water < current.high_water ||
             released_ranges->rewritten(locations.reused()))) {
            released_ranges.reset();
        }
        unpublish_reused(locations.reused());
        reachability_cache.invalidate(locations.reused());
        current = target;
        roots = target_roots;
        current_epoch = std::move(target_epoch);
        poisoned = false;
    }

    /// Bind redo to the admitted anchors and validate the target boundary before installation.
    [[nodiscard]] Result<void> recover(const Anchors& anchors, const WalHeader& header,
                                       const WalFrameLocations& locations, std::uint64_t physical_bytes,
                                       const std::filesystem::path& path,
                                       const std::optional<RootSet>& expected_base_roots) {
        const auto stale_peer = recovery_stale_peer(anchors, header);
        if (!stale_peer) {
            return std::unexpected(stale_peer.error());
        }
        const auto old_extent = main_extent(header.base.high_water);
        const auto new_extent = main_extent(header.target.high_water);
        if (!old_extent || !new_extent || physical_bytes < *old_extent || physical_bytes > *new_extent) {
            return std::unexpected(Error{ErrorCode::corruption, "paged main extent cannot match redo"});
        }
        const auto base_roots = read_main_boundary(main, header.base);
        if (!base_roots) {
            return std::unexpected(base_roots.error());
        }
        if (expected_base_roots && *base_roots != *expected_base_roots) {
            return page_error(ErrorCode::corruption,
                              "paged main base RootSet differs from the retained predecessor");
        }
        if (*stale_peer && **stale_peer != previous_anchor(header.base, *base_roots)) {
            return page_error(ErrorCode::corruption, "paged WAL and main anchors disagree");
        }
        if (uses_allocation_ledgers(*base_roots)) {
            return std::unexpected(
                Error{ErrorCode::unsupported, "paged allocator ledgers are outside this profile"});
        }
        const auto retired = reused_root(header, *base_roots);
        std::array<std::uint64_t, kRootCreditLimit> credit_scratch{};
        const auto consumed = consumed_credits(locations, retired, credit_scratch);
        if (auto checked = verify_consumed_credits(*base_roots, consumed, ErrorCode::corruption); !checked) {
            return checked;
        }
        if (auto checked = verify_reserve_pages(main, header.base, credits(*base_roots), consumed);
            !checked) {
            return checked;
        }
        const auto applying = retired.is_null() ? PageRef{} : header.target.root;
        if (auto checked = verify_previous_root_page(main, header.base, *base_roots, applying); !checked) {
            return checked;
        }
        const auto target_roots =
            read_boundary(header.target, [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) {
                return read_wal_overlay_page(main, wal, header, locations, ref, bytes);
            });
        if (!target_roots) {
            return std::unexpected(target_roots.error());
        }
        auto allocation = locations.reclaimed().empty()
                              ? verify_target_credits(*base_roots, *target_roots, consumed,
                                                      locations.reserved(), ErrorCode::corruption)
                              : verify_reclamation(main, header, *base_roots, *target_roots, locations,
                                                   ErrorCode::corruption);
        if (!allocation) {
            return allocation;
        }
        if (auto checked = verify_root_transition(header, *target_roots, retired, ErrorCode::corruption);
            !checked) {
            return checked;
        }

        const auto anchor_bytes = encode_anchor(header.target);
        if (!anchor_bytes) {
            return std::unexpected(anchor_bytes.error());
        }
        const auto first_slot = recovery_first_slot(anchors, header);
        poisoned = true;
        if (auto synced = bind_wal(wal, path, true); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        if (auto applied =
                install_physical(header, locations, *anchor_bytes, first_slot, AnchorMode::mirrored);
            !applied) {
            return indeterminate(std::move(applied.error()));
        }
        adopt(header.target, *target_roots, locations);
        return {};
    }

    /// Validate every fresh boundary against the exact durable overlay before applying any page.
    [[nodiscard]] Result<void> recover_deferred(const Anchors& anchors, const WalScan& scan,
                                                std::uint64_t physical_bytes,
                                                const std::filesystem::path& path) {
        const auto records = std::span{scan.deferred_records};
        if (records.empty() || records.size() > kRetainedWalRecords) {
            return page_error(ErrorCode::corruption, "deferred paged WAL is missing its checked chain");
        }
        const auto& base = records.front().header.base;
        const auto& target = records.back().header.target;
        const auto old_extent = main_extent(base.high_water);
        const auto new_extent = main_extent(target.high_water);
        if (!old_extent || !new_extent || physical_bytes < *old_extent || physical_bytes > *new_extent) {
            return page_error(ErrorCode::corruption, "paged main extent cannot match deferred redo");
        }
        const auto original = read_main_boundary(main, base);
        if (!original) {
            return std::unexpected(original.error());
        }
        if (original->credit_count != 0 || uses_allocation_ledgers(*original)) {
            return page_error(ErrorCode::corruption, "deferred paged WAL base has allocation credits");
        }
        const auto first = deferred_first_slot(anchors, deferred_checkpoint_base(base, *original), target);
        if (!first) {
            return std::unexpected(first.error());
        }
        if (auto checked = verify_previous_root_page(main, base, *original); !checked) {
            return checked;
        }
        RootSet latest = *original;
        for (std::size_t index = 0; index < records.size(); ++index) {
            const auto& header = records[index].header;
            const auto prefix = records.first(index + 1);
            const auto boundary = read_boundary(
                header.target,
                [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) -> Result<PageHeader> {
                    if (ref.id <= base.high_water) {
                        return read_main_page(main, base, ref, bytes);
                    }
                    const auto found = std::ranges::lower_bound(prefix, ref.id, {}, [](const auto& record) {
                        return record.header.target.high_water;
                    });
                    if (found == prefix.end() || ref.birth != found->header.target.generation) {
                        return page_error(ErrorCode::corruption,
                                          "deferred paged WAL boundary escapes its chain");
                    }
                    return read_wal_overlay_page(main, wal, found->header, found->locations, ref, bytes);
                });
            if (!boundary) {
                return std::unexpected(boundary.error());
            }
            if (boundary->credit_count != 0 || uses_allocation_ledgers(*boundary)) {
                return page_error(ErrorCode::corruption, "deferred paged WAL changes allocation credits");
            }
            if (auto checked = verify_root_transition(header, *boundary, {}, ErrorCode::corruption);
                !checked) {
                return checked;
            }
            latest = *boundary;
        }
        const auto encoded = encode_anchor(target);
        if (!encoded) {
            return std::unexpected(encoded.error());
        }
        poisoned = true;
        if (auto synced = bind_wal(wal, path, true); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        for (const auto& record : records) {
            if (auto applied = apply_wal_frames(main, wal, record.header, record.locations); !applied) {
                return indeterminate(std::move(applied.error()));
            }
        }
        if (auto installed = install_anchors(*encoded, *first, AnchorMode::mirrored); !installed) {
            return indeterminate(std::move(installed.error()));
        }
        adopt(target, latest, {});
        return {};
    }

    /// Recover a prepared provisional tail or a complete separately sealed target.
    [[nodiscard]] Result<void> recover_tail_intent(const Anchors& anchors, const WalScan& scan,
                                                   std::uint64_t physical_bytes,
                                                   const std::filesystem::path& path) {
        if (!scan.header || !scan.intent_crc) {
            return page_error(ErrorCode::corruption, "paged tail intent recovery authority is missing");
        }
        const auto& header = *scan.header;
        const auto base_extent = main_extent(header.base.high_water);
        const auto target_extent = main_extent(header.target.high_water);
        if (!base_extent || !target_extent || physical_bytes < *base_extent ||
            physical_bytes > *target_extent) {
            return page_error(ErrorCode::corruption, "paged main extent cannot match tail intent");
        }
        if (scan.state == WalState::intent_prepared) {
            const auto checked_base = checked_intent_base(main, anchors, header.base);
            if (!checked_base) {
                return std::unexpected(checked_base.error());
            }
            poisoned = true;
            if (auto synced = bind_wal(wal, path, true); !synced) {
                return indeterminate(std::move(synced.error()));
            }
            if (physical_bytes != *base_extent) {
                if (auto truncated = main.resize(*base_extent); !truncated) {
                    return indeterminate(std::move(truncated.error()));
                }
            }
            if (auto synced = main.sync(); !synced) {
                return indeterminate(std::move(synced.error()));
            }
            if (auto retired = retire_wal(); !retired) {
                return indeterminate(std::move(retired.error()));
            }
            adopt(header.base, *checked_base, {});
            return {};
        }
        if (scan.state != WalState::intent_sealed || physical_bytes != *target_extent) {
            return page_error(ErrorCode::corruption,
                              "paged sealed tail intent requires the complete home extent");
        }
        const auto stale_peer = recovery_stale_peer(anchors, header);
        if (!stale_peer) {
            return std::unexpected(stale_peer.error());
        }
        const auto base_roots = read_main_boundary(main, header.base);
        if (!base_roots) {
            return std::unexpected(base_roots.error());
        }
        if ((*stale_peer && **stale_peer != previous_anchor(header.base, *base_roots)) ||
            base_roots->credit_count != 0 || uses_allocation_ledgers(*base_roots)) {
            return page_error(ErrorCode::corruption,
                              "paged sealed tail intent differs from the base authority");
        }
        if (auto checked = verify_previous_root_page(main, header.base, *base_roots); !checked) {
            return checked;
        }
        if (auto checked = verify_intent_tail(main, header, *scan.intent_crc); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        const auto target_roots = read_main_boundary(main, header.target);
        if (!target_roots) {
            return std::unexpected(target_roots.error());
        }
        if (target_roots->credit_count != 0 || uses_allocation_ledgers(*target_roots)) {
            return page_error(ErrorCode::corruption, "paged sealed tail intent changes allocation credits");
        }
        if (auto checked = verify_root_transition(header, *target_roots, {}, ErrorCode::corruption);
            !checked) {
            return checked;
        }
        const auto anchor_bytes = encode_anchor(header.target);
        if (!anchor_bytes) {
            return std::unexpected(anchor_bytes.error());
        }
        poisoned = true;
        if (auto synced = bind_wal(wal, path, true); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        if (auto synced = main.sync(); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        if (auto installed =
                install_anchors(*anchor_bytes, recovery_first_slot(anchors, header), AnchorMode::mirrored);
            !installed) {
            return indeterminate(std::move(installed.error()));
        }
        adopt(header.target, *target_roots, {});
        return {};
    }

    /// Reconcile a complete metadata marker. Only unacknowledged, fresh content may be rolled back.
    [[nodiscard]] Result<void> recover_cow_intent(const Anchors& anchors, const WalScan& scan,
                                                  std::uint64_t physical_bytes,
                                                  const std::filesystem::path& path) {
        if (!scan.header || !scan.header->cow_intent() || !scan.intent_crc ||
            scan.state != WalState::cow_prepared) {
            return page_error(ErrorCode::corruption, "paged COW intent recovery authority is missing");
        }
        const auto& header = *scan.header;
        const auto base_extent = main_extent(header.base.high_water);
        const auto target_extent = main_extent(header.target.high_water);
        if (!base_extent || !target_extent || physical_bytes < *base_extent ||
            physical_bytes > *target_extent) {
            return page_error(ErrorCode::corruption, "paged main extent cannot match COW intent");
        }
        const auto base_roots = checked_cow_base(main, anchors, header);
        if (!base_roots) {
            return std::unexpected(base_roots.error());
        }
        bool complete = false;
        if (physical_bytes == *target_extent) {
            const auto checked = verify_intent_tail(main, header, *scan.intent_crc);
            if (!checked) {
                return std::unexpected(checked.error());
            }
            complete = *checked;
        }
        auto recovered = *base_roots;
        if (complete) {
            const auto target_roots = read_main_boundary(main, header.target);
            if (!target_roots) {
                return std::unexpected(target_roots.error());
            }
            if (target_roots->credit_count != 0 || uses_allocation_ledgers(*target_roots)) {
                return page_error(ErrorCode::corruption, "paged COW intent changes allocation credits");
            }
            if (auto checked = verify_root_transition(header, *target_roots, {}, ErrorCode::corruption);
                !checked) {
                return checked;
            }
            recovered = *target_roots;
        }
        const auto& selected = complete ? header.target : header.base;
        const auto anchor_bytes = encode_anchor(selected);
        if (!anchor_bytes) {
            return std::unexpected(anchor_bytes.error());
        }

        const auto target_slot = static_cast<std::size_t>(header.target.generation % 2);
        const auto& peer = anchors[target_slot];
        poisoned = true;
        if (auto synced = bind_wal(wal, path, true); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        if (complete || !peer || *peer == header.target) {
            // Never overwrite the preserved base slot, even while repairing a complete target.
            if (auto written = main.write(target_slot * kPageBytes, *anchor_bytes); !written) {
                return indeterminate(std::move(written.error()));
            }
        }
        if (!complete && physical_bytes != *base_extent) {
            if (auto truncated = main.resize(*base_extent); !truncated) {
                return indeterminate(std::move(truncated.error()));
            }
        }
        // The exact marker and untouched base still authorize any interrupted repair or truncation.
        if (auto synced = main.sync(); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        if (auto retired = retire_wal(); !retired) {
            return indeterminate(std::move(retired.error()));
        }
        adopt(selected, recovered, {});
        return {};
    }
};

/// Retain the exclusively opened native implementation returned by the factory.
File::File(ConstructionToken, std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

File::~File() = default;

/// Initialize a private staged file and install its empty anchor pair.
Result<std::unique_ptr<File>> File::create(const std::filesystem::path& path, Identity identity,
                                           Limits limits) {
    if (auto admitted = admit_owner(limits); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    if (path.empty()) {
        return page_error(ErrorCode::invalid_argument, "paged main path is empty");
    }

    bool published = false;
    try {
        const Anchor initial{0, 0, identity, {}};
        auto anchors = encode_anchor(initial);
        if (!anchors) {
            return std::unexpected(std::move(anchors.error()));
        }
        auto result = std::make_unique<File>(ConstructionToken{}, std::make_unique<Impl>());
        auto& state = *result->impl_;
        state.limits = limits;
        const auto wal_path = wal_name(path);
        const auto existing_wal = state.wal.open_existing(wal_path);
        if (!existing_wal) {
            return std::unexpected(existing_wal.error());
        }
        if (*existing_wal) {
            return std::unexpected(Error{ErrorCode::conflict, "paged destination has an existing WAL"});
        }
        // A caller can request the staging basename itself, including a case variant on APFS.
        // Match only the invariant numeric suffix and keep the alternate disjoint from both names.
        const auto suffix = "-" + std::to_string(identity.low) + "-" + std::to_string(identity.high);
        auto staged = path.parent_path() / (".glifistore-paged-stage" + suffix);
        if (path.filename().native().ends_with(suffix)) {
            staged += "-private";
        }
        StagedName cleanup{staged};
        const auto opened = state.main.open(staged);
        if (!opened) {
            return std::unexpected(opened.error());
        }
        if (!*opened) {
            return std::unexpected(Error{ErrorCode::busy, "paged staging name is already owned"});
        }
        cleanup.owned = true;
        if (auto locked = state.main.lock(); !locked) {
            return std::unexpected(std::move(locked.error()));
        }
        for (const auto offset : {std::size_t{0}, kPageBytes}) {
            if (auto written = state.main.write(offset, *anchors); !written) {
                return std::unexpected(std::move(written.error()));
            }
        }
        if (auto synced = state.main.sync(); !synced) {
            return std::unexpected(std::move(synced.error()));
        }
        if (auto installed = vfs::detail::install_new(staged, path); !installed) {
            return std::unexpected(std::move(installed.error()));
        }
        published = true;
        std::error_code failure;
        std::filesystem::remove(staged, failure);
        if (failure) {
            return indeterminate(Error{ErrorCode::io, "paged main installed but staging unlink failed"});
        }
        cleanup.owned = false;
        if (auto synced = vfs::detail::sync_parent(path); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        if (auto bound = bind_wal(state.wal, wal_path, false); !bound) {
            return indeterminate(std::move(bound.error()));
        }
        state.current = initial;
        return result;
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{published ? ErrorCode::indeterminate : ErrorCode::limit, {}});
    }
}

/// Require an existing V3 file.
Result<std::unique_ptr<File>> File::open(const std::filesystem::path& path, Limits limits) {
    return open_impl(path, limits, std::nullopt);
}

/// Allow non-replacing creation only when the native existing-only open reports absence.
Result<std::unique_ptr<File>> File::open_or_create(const std::filesystem::path& path, Identity identity,
                                                   Limits limits) {
    return open_impl(path, limits, identity);
}

/// Acquire the existing file, admit its root boundary and reconcile any bound WAL.
Result<std::unique_ptr<File>> File::open_impl(const std::filesystem::path& path, Limits limits,
                                              std::optional<Identity> create_identity) {
    if (auto admitted = admit_owner(limits); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    std::unique_ptr<File> result;
    try {
        result = std::make_unique<File>(ConstructionToken{}, std::make_unique<Impl>());
        auto& state = *result->impl_;
        state.limits = limits;
        const auto opened = state.main.open_existing(path);
        if (!opened) {
            return std::unexpected(opened.error());
        }
        if (!*opened) {
            if (create_identity) {
                return create(path, *create_identity, limits);
            }
            return std::unexpected(Error{ErrorCode::io, "paged main file does not exist"});
        }
        if (auto locked = state.main.lock(); !locked) {
            return std::unexpected(std::move(locked.error()));
        }
        const auto extent = state.main.size();
        if (!extent) {
            return std::unexpected(extent.error());
        }
        if (*extent < kDataOffset || *extent > kMaxFileOffset) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid paged main extent"});
        }
        if (*extent > limits.main_bytes) {
            return std::unexpected(Error{ErrorCode::limit, "paged main exceeds configured byte quota"});
        }
        const auto anchors = read_anchors(state.main);
        if (!anchors) {
            return std::unexpected(anchors.error());
        }
        const auto wal_path = wal_name(path);
        const auto wal_open = state.wal.open_existing(wal_path);
        if (!wal_open) {
            return std::unexpected(wal_open.error());
        }
        if (*wal_open) {
            if (auto locked = state.wal.lock(); !locked) {
                return std::unexpected(std::move(locked.error()));
            }
        }
        const auto scan = *wal_open ? inspect_wal(state.wal, limits.wal_bytes, limits.main_bytes)
                                    : Result<WalScan>{WalScan{WalState::empty, std::nullopt}};
        if (!scan) {
            return std::unexpected(scan.error());
        }
        if (scan->state == WalState::cow_prepared) {
            if (auto recovered = state.recover_cow_intent(*anchors, *scan, *extent, wal_path); !recovered) {
                return std::unexpected(std::move(recovered.error()));
            }
            return result;
        }
        if (scan->state == WalState::intent_prepared || scan->state == WalState::intent_sealed) {
            if (auto recovered = state.recover_tail_intent(*anchors, *scan, *extent, wal_path); !recovered) {
                return std::unexpected(std::move(recovered.error()));
            }
            return result;
        }
        if (scan->state == WalState::complete) {
            if (scan->header->deferred_home()) {
                if (auto recovered = state.recover_deferred(*anchors, *scan, *extent, wal_path); !recovered) {
                    return std::unexpected(std::move(recovered.error()));
                }
                return result;
            }
            if (auto recovered = state.recover(*anchors, *scan->header, scan->locations, *extent, wal_path,
                                               scan->retained_base_roots);
                !recovered) {
                return std::unexpected(std::move(recovered.error()));
            }
            return result;
        }

        if (!anchors->front() || !anchors->back()) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged clean or incomplete WAL anchors disagree"});
        }
        auto selected = *anchors->front();
        const Anchor* peer = nullptr;
        if (anchors->front() != anchors->back()) {
            const auto high_slot =
                static_cast<std::size_t>(anchors->front()->generation < anchors->back()->generation);
            selected = *(*anchors)[high_slot];
            peer = &*(*anchors)[1 - high_slot];
            if (!*wal_open || high_slot != selected.generation % 2 ||
                !possible_previous_anchor(selected, *peer)) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged clean or incomplete WAL anchors disagree"});
            }
        }
        if (scan->header && scan->header->base != selected) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged clean or incomplete WAL anchors disagree"});
        }
        if (const auto expected = main_extent(selected.high_water); !expected || *expected != *extent) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged stable main extent does not match anchor"});
        }
        const auto roots = read_main_boundary(state.main, selected);
        if (!roots) {
            return std::unexpected(roots.error());
        }
        if (peer && *peer != previous_anchor(selected, *roots)) {
            return page_error(ErrorCode::corruption, "paged clean or incomplete WAL anchors disagree");
        }
        if (scan->header && (scan->header->metadata_intent() || scan->header->deferred_home()) &&
            (roots->credit_count != 0 || uses_allocation_ledgers(*roots))) {
            return page_error(ErrorCode::corruption,
                              "paged incomplete tail intent has unsupported allocation");
        }
        if (auto checked = verify_reserve_pages(state.main, selected, credits(*roots)); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        if (auto checked = verify_previous_root_page(state.main, selected, *roots); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        if (scan->state == WalState::incomplete) {
            if (auto cleared = state.wal.resize(0); !cleared) {
                return std::unexpected(std::move(cleared.error()));
            }
        }
        if (*wal_open && scan->state == WalState::empty) {
            if (auto synced = vfs::detail::sync_parent(wal_path); !synced) {
                return std::unexpected(std::move(synced.error()));
            }
            state.pending_empty_wal_sync = true;
        } else {
            if (auto bound = bind_wal(state.wal, wal_path, *wal_open); !bound) {
                return std::unexpected(std::move(bound.error()));
            }
        }
        state.current = selected;
        state.roots = *roots;
        return result;
    } catch (const std::bad_alloc&) {
        const auto code = result && result->impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit;
        return std::unexpected(Error{code, {}});
    }
}

Limits File::limits() const noexcept {
    return impl_->limits;
}

/// Return the current anchor only while the owner remains determinate.
std::optional<CommitMetrics> File::last_commit_metrics() const noexcept {
    return impl_->last_commit;
}

Result<Anchor> File::anchor() const {
    if (impl_->poisoned) {
        return page_error(ErrorCode::indeterminate, "paged file must be reopened");
    }
    return impl_->current;
}

/// Return the roots paired with the current healthy anchor.
Result<RootSet> File::root_set() const {
    if (impl_->poisoned) {
        return page_error(ErrorCode::indeterminate, "paged file must be reopened");
    }
    return impl_->roots;
}

Result<void> File::checkpoint() {
    if (auto settled = settle_checkpoint(); !settled) {
        return settled;
    }
    const auto& state = *impl_;
    const auto interval = state.limits.checkpoint_release_interval;
    const auto generation = state.current.generation;
    if (interval == 0 || generation < state.last_release_generation ||
        generation - state.last_release_generation < interval) {
        return {};
    }
    // Only participant admission can defer the census. Preserve errors from every subsequent step.
    if (!state.reclamation_participants_clear()) {
        return {};
    }
    auto released = release_ranges(true);
    if (!released) {
        return std::unexpected(std::move(released.error()));
    }
    return {};
}

std::size_t File::checkpoint_records_for_writer() const noexcept {
    const auto& state = *impl_;
    // A failed prefix settlement also sets retirement_pending, even after truncation.
    // Only a standalone installed record contributes one when the prefix is empty.
    if (state.retained_wal_records != 0) {
        return state.retained_wal_records;
    }
    return static_cast<std::size_t>(state.retirement_pending);
}

/// Perform only the mandatory redo work, independently of physical maintenance.
Result<void> File::settle_checkpoint(std::unique_lock<std::shared_mutex>* read_gate) try {
    if (read_gate && !read_gate->owns_lock()) {
        return page_error(ErrorCode::invalid_argument, "checkpoint settlement needs an owned gate");
    }
    auto& state = *impl_;
    if (state.poisoned) {
        return page_error(ErrorCode::indeterminate, "paged file must be reopened");
    }
    if (state.pending_empty_wal_sync) {
        if (auto synced = state.wal.sync(); !synced) {
            return synced;
        }
        state.pending_empty_wal_sync = false;
    }
    return state.retire_prefix(read_gate);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
}

std::optional<PageRef> File::reusable_root_destination() const noexcept {
    return impl_->reusable_root_destination();
}

Result<void> File::verify_reachable_content(std::unique_lock<std::shared_mutex>* read_gate) const try {
    if (read_gate && !read_gate->owns_lock()) {
        return page_error(ErrorCode::invalid_argument, "content verification needs an owned gate");
    }
    const auto owner = anchor();
    if (!owner) {
        return std::unexpected(owner.error());
    }
    if (owner->generation == 0) {
        return {};
    }
    const auto& state = *impl_;
    if (uses_allocation_ledgers(state.roots)) {
        return page_error(ErrorCode::unsupported, "paged content verification excludes allocation ledgers");
    }
    if (owner->high_water > kMaxMaintenancePageIds) {
        return page_error(ErrorCode::limit, "paged content verification exceeds the physical census limit");
    }
    if (auto checked = verify_current_boundary(state.main, *owner, state.roots); !checked) {
        return checked;
    }
    // The writer freezes the current roots and main images. No shared maintenance cache is borrowed.
    if (read_gate) {
        read_gate->unlock();
    }
    // A previous maintenance witness cannot qualify fresh reads. No selection or reuse follows.
    return inspect_content(state.main, *owner, state.roots, [](std::uint64_t) -> Result<void> { return {}; });
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot verify paged content");
}

Result<void> File::backup_to(const std::filesystem::path& destination,
                             std::unique_lock<std::shared_mutex>* read_gate) {
    bool published = false;
    try {
        if (read_gate && !read_gate->owns_lock()) {
            return page_error(ErrorCode::invalid_argument, "paged backup read gate is not held");
        }
        const auto owner = anchor();
        if (!owner) {
            return std::unexpected(owner.error());
        }
        if (!destination.has_filename() || destination == ":memory:" ||
            destination.native().find(std::filesystem::path::value_type{}) != destination.native().npos) {
            return page_error(ErrorCode::invalid_argument, "invalid paged backup destination");
        }
        const auto wal_path = wal_name(destination);
        // A distinct suffix as short as the required sidecar fits the same component budget.
        auto staged = destination;
        staged += ".tmp";
        for (const auto& name : {std::cref(destination), std::cref(wal_path), std::cref(staged)}) {
            if (auto vacant = require_absent_backup_name(name.get()); !vacant) {
                return vacant;
            }
        }
        if (auto settled = settle_checkpoint(); !settled) {
            return settled;
        }
        const auto& state = *impl_;
        const auto settled = verify_settled_pair(state.main, state.wal, *owner, state.roots);
        if (!settled) {
            return std::unexpected(settled.error());
        }
        // The independent writer lock freezes even unreachable bytes and both anchor slots.
        // From here the source lends only positional reads. Target cleanup needs no file gate.
        if (read_gate) {
            read_gate->unlock();
        }
        StagedName cleanup{staged};
        NativeFile image;
        const auto opened = image.open(staged);
        if (!opened) {
            return std::unexpected(opened.error());
        }
        if (!*opened) {
            return page_error(ErrorCode::busy, "paged backup staging name is already owned");
        }
        cleanup.owned = true;
        if (auto locked = image.lock(); !locked) {
            return locked;
        }
        if (auto copied = copy_verified_extent(state.main, image, settled->extent); !copied) {
            return copied;
        }
        // Alternating clean roots require the sidecar to exist before the first possible reopen.
        StagedName sidecar{wal_path};
        NativeFile wal;
        const auto created = wal.open(wal_path);
        if (!created) {
            return std::unexpected(created.error());
        }
        if (!*created) {
            return page_error(ErrorCode::conflict, "paged backup WAL appeared during publication");
        }
        sidecar.owned = true;
        if (auto locked = wal.lock(); !locked) {
            return locked;
        }
        if (auto bound = bind_wal(wal, wal_path, true); !bound) {
            return bound;
        }
        if (auto installed = vfs::detail::install_new(staged, destination); !installed) {
            return installed;
        }
        published = true;
        sidecar.owned = false;
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        // The WAL must survive publication even if the private alias has not yet been removed.
        if (const auto stop = std::exchange(backup_testing::after_link, nullptr)) {
            stop();
        }
#endif
        std::error_code failure;
        std::filesystem::remove(staged, failure);
        if (failure) {
            return indeterminate(Error{ErrorCode::io, "paged backup installed but staging unlink failed"});
        }
        cleanup.owned = false;
        if (auto synced = vfs::detail::sync_parent(destination); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        return {};
    } catch (const std::bad_alloc&) {
        const bool source_uncertain = (!read_gate || read_gate->owns_lock()) && impl_->poisoned;
        return std::unexpected(
            Error{published || source_uncertain ? ErrorCode::indeterminate : ErrorCode::limit, {}});
    }
}

/// Admit only the complement of both durable content graphs beneath an empty redo horizon.
Result<std::size_t> File::release_unreachable_space() {
    return release_ranges(false);
}

Result<std::size_t> File::release_ranges(bool checkpoint_settled) try {
    auto& state = *impl_;
    const auto owner = anchor();
    if (!owner) {
        return std::unexpected(owner.error());
    }
    if (owner->generation == 0) {
        return std::size_t{0};
    }
    if (uses_allocation_ledgers(state.roots)) {
        return page_error(ErrorCode::unsupported, "paged space release excludes allocation ledgers");
    }
    if (owner->high_water > kMaxMaintenancePageIds) {
        return page_error(ErrorCode::limit, "paged space release exceeds the physical census limit");
    }
    if (!state.reclamation_participants_clear()) {
        return page_error(ErrorCode::busy, "paged space release is blocked by an older reader");
    }
    if (!checkpoint_settled) {
        if (auto settled = settle_checkpoint(); !settled) {
            return std::unexpected(std::move(settled.error()));
        }
    }
    auto boundary = verify_settled_pair(state.main, state.wal, *owner, state.roots);
    if (!boundary) {
        return std::unexpected(std::move(boundary.error()));
    }
    const auto& peer = boundary->peer;
    const auto physical = boundary->extent;
    if (auto checked = verify_current_boundary(state.main, *owner, state.roots); !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    auto census = ReclamationCensus::create(owner->high_water);
    if (!census) {
        return std::unexpected(std::move(census.error()));
    }
    const auto protect = [&](const Anchor& active, const RootSet& boundary) -> Result<void> {
        if (uses_allocation_ledgers(boundary)) {
            return page_error(ErrorCode::unsupported, "paged space release excludes historical ledgers");
        }
        // Predecessor credits can now be checked successor images. Preserve the addresses
        // without granting either reuse authority or a right to read their old preimages.
        for (const auto ref : {active.root, boundary.previous_root}) {
            if (!ref.is_null()) {
                if (auto marked = census->mark(ref.id); !marked) {
                    return marked;
                }
            }
        }
        for (const auto id : credits(boundary)) {
            if (auto marked = census->mark(id); !marked) {
                return marked;
            }
        }
        if (boundary.catalog.is_null()) {
            return {};
        }
        return inspect_content(state.main, active, boundary,
                               [&](std::uint64_t id) { return census->mark(id); });
    };
    if (auto checked = protect(*owner, state.roots); !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    if (peer != *owner) {
        const auto historical = read_main_boundary(state.main, peer);
        if (!historical) {
            return std::unexpected(historical.error());
        }
        if (auto checked = protect(peer, *historical); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
    }
    // A caller asking for an explicit count always submits the entire checked complement.
    auto known = checkpoint_settled && state.released_ranges ? state.released_ranges->ranges()
                                                             : std::span<const ReleasedRanges::Run>{};
    std::unique_ptr<ReleasedRanges> proposed;
    if (state.limits.checkpoint_release_interval != 0) {
        try {
            proposed = std::make_unique<ReleasedRanges>();
        } catch (const std::bad_alloc&) {
            // Optional storage can only affect the number of repeated submissions at a later checkpoint.
        }
    }
    std::size_t submitted = 0;
    const auto release = [&](std::uint64_t first, std::uint64_t end) -> Result<void> {
        const auto offset = page_offset(first);
        if (!offset) {
            return std::unexpected(offset.error());
        }
        const auto pages = end - first;
        if (*offset > physical || pages > (physical - *offset) / kPageBytes) {
            return page_error(ErrorCode::corruption, "paged absent range exceeds owned extent");
        }
        if (submitted == 0) {
            state.cache_index.clear();
            state.cache.clear();
            state.reachability_cache = {};
        }
        if (auto issued = state.main.punch_hole(*offset, static_cast<std::size_t>(pages) * kPageBytes);
            !issued) {
            return issued;
        }
        submitted += static_cast<std::size_t>(pages);
        return {};
    };
    const auto checked =
        census->visit_absent_runs([&](std::uint64_t first, std::uint64_t pages) -> Result<void> {
            // The entire admitted census is bounded by the maintenance page cap, including this sentinel.
            const auto end = first + pages;
            if (proposed) {
                proposed->remember(first, end);
            }
            // The census and receipts are ordered. Carry a partially overlapping receipt to the next run.
            while (!known.empty() && known.front().first < end) {
                const auto previous = known.front();
                if (first < previous.first) {
                    if (auto issued = release(first, previous.first); !issued) {
                        return issued;
                    }
                }
                if (previous.end >= end) {
                    return {};
                }
                first = std::max(first, previous.end);
                known = known.subspan(1);
            }
            return release(first, end);
        });
    if (!checked) {
        return std::unexpected(std::move(checked.error()));
    }
    if (submitted != 0) {
        if (auto synced = state.main.sync(); !synced) {
            return std::unexpected(std::move(synced.error()));
        }
    }
    state.released_ranges = std::move(proposed);
    state.last_release_generation = owner->generation;
    return submitted;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
}

Result<std::size_t> File::reclaim_pages() try {
    auto& state = *impl_;
    const auto base = anchor();
    if (!base) {
        return std::unexpected(base.error());
    }
    const auto base_roots = state.roots;
    if (uses_allocation_ledgers(base_roots)) {
        return page_error(ErrorCode::unsupported, "paged allocator ledgers are outside this profile");
    }
    if (base->generation == 0 || base_roots.credit_count == kRootCreditLimit) {
        return std::size_t{0};
    }
    if (!state.reclamation_participants_clear()) {
        return page_error(ErrorCode::busy, "paged reclamation is blocked by an older reader");
    }
    constexpr auto overhead = kWalHeaderBytes + kWalFooterBytes;
    if (base->generation == std::numeric_limits<std::uint64_t>::max() ||
        base->high_water > kMaxMaintenancePageIds || state.limits.wal_bytes < overhead + 2 * kWalFrameBytes) {
        return page_error(ErrorCode::limit, "paged reclamation exceeds the admitted extent");
    }
    const auto generation = base->generation + 1;
    const auto reuse = state.reusable_root_destination();
    const auto high_water = base->high_water + (reuse ? 0U : 1U);
    const auto extent = main_extent(high_water);
    if (!extent || *extent > state.limits.main_bytes) {
        return page_error(ErrorCode::limit, "paged reclamation cannot allocate its successor root");
    }
    const Anchor target{generation, high_water, base->identity,
                        reuse.value_or(PageRef{high_water, generation}), base->mode};

    const auto capacity = std::min<std::uint64_t>({kRootCreditLimit - base_roots.credit_count,
                                                   kRootCreditLimit - (reuse ? 1U : 0U),
                                                   (state.limits.wal_bytes - overhead) / kWalFrameBytes - 1});
    std::array<std::uint64_t, kRootCreditLimit> candidates{};
    std::size_t count = 0;
    {
        // The census tracks physical addresses independently of incarnation. Every edge read verifies
        // the qualified incarnation before the graph can authorize any unreachable address.
        auto census = ReclamationCensus::create(base->high_water);
        if (!census) {
            return std::unexpected(std::move(census.error()));
        }
        std::optional<Error> scratch_failure;
        if (auto checked = inspect_content(
                state.main, *base, base_roots,
                [&](std::uint64_t id) -> Result<void> {
                    // Scratch failure must not mask a reached graph failure.
                    if (!scratch_failure) {
                        if (auto marked = census->mark(id); !marked) {
                            scratch_failure.emplace(std::move(marked.error()));
                        }
                    }
                    return {};
                },
                &state.reachability_cache);
            !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        if (scratch_failure) {
            return std::unexpected(std::move(*scratch_failure));
        }
        auto selected = census->select(base->root, base_roots, std::span{candidates}.first(capacity));
        if (!selected) {
            return std::unexpected(std::move(selected.error()));
        }
        count = *selected;
    }
    if (count == 0) {
        return std::size_t{0};
    }
    auto successor = base_roots;
    successor.generation = generation;
    successor.high_water = high_water;
    successor.previous_root = base->root;
    if (target.mode == AnchorMode::alternating) {
        successor.previous_high_water = base->high_water;
        successor.previous_mode = base->mode;
    }
    const auto selected = std::span{candidates}.first(count);
    std::ranges::copy(selected,
                      successor.credits.begin() + static_cast<std::ptrdiff_t>(successor.credit_count));
    successor.credit_count += count;
    std::ranges::sort(std::span{successor.credits}.first(successor.credit_count));
    auto root = encode_root_set(target, successor);
    if (!root) {
        return std::unexpected(root.error());
    }
    std::vector<PageImage> images;
    images.reserve(count + 1);
    for (const auto id : selected) {
        auto page = encode_page(PageKind::reserve, {id, generation}, base->identity, {});
        if (!page) {
            return std::unexpected(page.error());
        }
        images.push_back(std::move(*page));
    }
    const auto position = std::ranges::lower_bound(selected, target.root.id) - selected.begin();
    images.insert(images.begin() + position, std::move(*root));
    const Impl::ReclamationSelection proof{&state, *base, base_roots, selected};
    if (auto committed = state.commit_resident(target, images, nullptr, &proof); !committed) {
        return std::unexpected(std::move(committed.error()));
    }
    return count;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
}

/// Stage enrollment before the file records its first current epoch.
Result<std::shared_ptr<const RootEpoch>> File::pin_root_epoch() {
    auto& state = *impl_;
    if (state.poisoned) {
        return page_error(ErrorCode::indeterminate, "paged file must be reopened");
    }
    if (state.current_epoch) {
        return state.current_epoch;
    }
    auto registry = EpochRegistry::create(state.current.identity, state.limits.snapshot_epochs);
    if (!registry) {
        return std::unexpected(std::move(registry.error()));
    }
    auto epoch = (*registry)->register_epoch(state.current, state.roots);
    if (!epoch) {
        return epoch;
    }
    state.epochs = std::move(*registry);
    state.current_epoch = *epoch;
    return epoch;
}

const std::shared_ptr<const RootEpoch>& File::published_epoch_for_writer() const noexcept {
    assert(!impl_->poisoned && impl_->current_epoch);
    return impl_->current_epoch;
}

/// Admit the healthy snapshot and reject invalid or reserved read coordinates.
Result<Anchor> File::admit_page_read(PageRef ref, PageKind kind, std::size_t extent) const {
    auto current = anchor();
    if (!current) {
        return std::unexpected(std::move(current.error()));
    }
    if (auto admitted = admit_page_coordinates(*current, impl_->roots, ref, kind, extent); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    return current;
}

/// Verify ownership, extent and role in scratch before copying to the caller.
Result<void> File::read_page(PageRef ref, PageKind kind, std::span<std::byte> destination) const {
    auto current = admit_page_read(ref, kind, destination.size());
    if (!current) {
        return std::unexpected(std::move(current.error()));
    }
    return copy_typed_main_page(impl_->main, *current, ref, kind, destination);
}

Result<void> File::admit_snapshot_read(const RootEpoch& epoch, PageRef ref, PageKind kind,
                                       std::size_t extent) const {
    const auto& state = *impl_;
    if (state.poisoned) {
        return page_error(ErrorCode::indeterminate, "paged file must be reopened");
    }
    if (!state.epochs || !state.epochs->owns(epoch) || kind == PageKind::reserve ||
        (kind == PageKind::root_set && ref != epoch.anchor().root)) {
        return page_error(ErrorCode::invalid_argument, "invalid paged snapshot read authority");
    }
    if (auto admitted = admit_page_coordinates(epoch.anchor(), epoch.roots(), ref, kind, extent); !admitted) {
        return admitted;
    }
    if (!state.transport_retired.is_null() && ref.id == state.transport_retired.id) {
        // The pre-transfer page was independently checked while readers were excluded.
        // No retained epoch can grant RootSet authority to this address. For malformed
        // content references, preserve the original envelope/role rejection.
        return page_error(ErrorCode::corruption, ref == state.transport_retired
                                                     ? "paged page role mismatch"
                                                     : "paged page identity or birth differs from reference");
    }
    return {};
}

bool File::owns_epoch(const RootEpoch& epoch) const noexcept {
    return impl_->epochs && impl_->epochs->owns(epoch);
}

bool File::owns_epoch_owner(const std::shared_ptr<const RootEpoch>& epoch) const noexcept {
    return impl_->epochs && impl_->epochs->owns_epoch_owner(epoch);
}

Result<void> File::read_snapshot_page(const RootEpoch& epoch, PageRef ref, PageKind kind,
                                      std::span<std::byte> destination) const {
    if (auto admitted = admit_snapshot_read(epoch, ref, kind, destination.size()); !admitted) {
        return admitted;
    }
    return copy_typed_main_page(impl_->main, epoch.anchor(), ref, kind, destination);
}

Result<RowPageView> File::read_row_page(PageRef ref, std::uint64_t table, std::uint64_t schema_version,
                                        PageImage& scratch) const {
    auto current = admit_page_read(ref, PageKind::row, scratch.size());
    if (!current) {
        return std::unexpected(std::move(current.error()));
    }
    return read_owned_row_page(*current, ref, table, schema_version, scratch);
}

Result<RowPageView> File::read_snapshot_row_page(const RootEpoch& epoch, PageRef ref, std::uint64_t table,
                                                 std::uint64_t schema_version, PageImage& scratch) const {
    if (auto admitted = admit_snapshot_read(epoch, ref, PageKind::row, scratch.size()); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    return read_owned_row_page(epoch.anchor(), ref, table, schema_version, scratch);
}

Result<RowPageView> File::read_owned_row_page(const Anchor& owner, PageRef ref, std::uint64_t table,
                                              std::uint64_t schema_version, PageImage& scratch) const {
    auto envelope = read_typed_main_page(impl_->main, owner, ref, PageKind::row, scratch);
    if (!envelope) {
        return std::unexpected(std::move(envelope.error()));
    }
    if (table == 0 || schema_version == 0) {
        return page_error(ErrorCode::invalid_argument, "invalid expected paged row-page owner");
    }
    const auto body = std::span<const std::byte>{scratch}.subspan(kPageHeaderBytes, envelope->payload_size);
    return RowPageView::open_body(body, ref, table, schema_version);
}

Result<RowDirectoryView> File::read_snapshot_row_directory(const RootEpoch& epoch, PageRef ref,
                                                           std::uint64_t table, PageImage& scratch) const {
    if (auto admitted = admit_snapshot_read(epoch, ref, PageKind::row_directory, scratch.size()); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    auto envelope = read_typed_main_page(impl_->main, epoch.anchor(), ref, PageKind::row_directory, scratch);
    if (!envelope) {
        return std::unexpected(std::move(envelope.error()));
    }
    if (table == 0) {
        return page_error(ErrorCode::invalid_argument, "invalid expected paged row-directory owner");
    }
    const auto body = std::span<const std::byte>{scratch}.subspan(kPageHeaderBytes, envelope->payload_size);
    return RowDirectoryView::open_body(body, ref, table);
}

Result<PrimaryIndexView> File::read_snapshot_primary_index(const RootEpoch& epoch, PageRef ref,
                                                           PrimaryIndexBinding binding, PageImage& scratch,
                                                           const PrimaryIndexPageReader& reader) const {
    if (auto admitted = admit_snapshot_read(epoch, ref, PageKind::index, scratch.size()); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    auto envelope = read_typed_main_page(impl_->main, epoch.anchor(), ref, PageKind::index, scratch);
    if (!envelope) {
        return std::unexpected(std::move(envelope.error()));
    }
    const auto body = std::span<const std::byte>{scratch}.subspan(kPageHeaderBytes, envelope->payload_size);
    return PrimaryIndexView::open_body(body, ref, epoch.anchor().identity, binding, reader);
}

Result<OverflowIndexView> File::read_snapshot_overflow_index(const RootEpoch& epoch, PageRef ref,
                                                             OverflowOwner owner, PageImage& scratch) const {
    if (auto admitted = admit_snapshot_read(epoch, ref, PageKind::overflow_index, scratch.size());
        !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    auto envelope = read_typed_main_page(impl_->main, epoch.anchor(), ref, PageKind::overflow_index, scratch);
    if (!envelope) {
        return std::unexpected(std::move(envelope.error()));
    }
    const auto body = std::span<const std::byte>{scratch}.subspan(kPageHeaderBytes, envelope->payload_size);
    return OverflowIndexView::open_body(body, ref, epoch.anchor().identity, owner);
}

Result<std::span<const std::byte>> File::read_snapshot_overflow_chunk(const RootEpoch& epoch, PageRef ref,
                                                                      OverflowOwner owner,
                                                                      std::uint32_t ordinal,
                                                                      PageImage& scratch) const {
    if (auto admitted = admit_snapshot_read(epoch, ref, PageKind::overflow_chunk, scratch.size());
        !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    auto envelope = read_typed_main_page(impl_->main, epoch.anchor(), ref, PageKind::overflow_chunk, scratch);
    if (!envelope) {
        return std::unexpected(std::move(envelope.error()));
    }
    const auto body = std::span<const std::byte>{scratch}.subspan(kPageHeaderBytes, envelope->payload_size);
    return OverflowIndexView::open_chunk_body(body, ref, epoch.anchor().identity, owner, ordinal);
}

Result<void>
File::read_snapshot_overflow_into(const RootEpoch& epoch, const OverflowIndexView& index,
                                  std::span<std::byte> output, std::uint64_t available_pages,
                                  const std::function<Result<void>(PageRef, std::size_t)>& admission) const {
    constexpr auto kind = PageKind::overflow_chunk;
    if (!admission || index.identity() != epoch.anchor().identity) {
        return page_error(ErrorCode::invalid_argument, "invalid paged snapshot overflow index authority");
    }
    constexpr std::size_t kWindowPages = 8;
    static_assert(sizeof(PageImage) == kPageBytes);
    std::array<PageImage, kWindowPages> window;
    std::size_t first = 0;
    std::size_t count = 0;
    bool batching = true;
    const auto requested = output.empty() ? 0 : 1 + (output.size() - 1) / kOverflowChunkBytes;

    // A speculative failure has no authority over the next reached single-page read.
    const auto prepare = [&](std::uint32_t ordinal, PageRef ref) -> bool {
        count = 0;
        if (!batching || ordinal >= requested || ordinal >= index.size() || ordinal >= available_pages) {
            return false;
        }
        const auto allowance =
            static_cast<std::size_t>(std::min<std::uint64_t>(kWindowPages, available_pages - ordinal));
        const auto bound = std::min({allowance, requested - ordinal, index.size() - ordinal});
        if (bound < 2) {
            return false;
        }
        try {
            std::size_t pages = 0;
            for (; pages < bound; ++pages) {
                const auto next = index.chunk(ordinal + static_cast<std::uint32_t>(pages));
                if (!next || next->id < ref.id || next->id - ref.id != pages ||
                    !valid_content_ref(epoch.anchor(), *next) ||
                    !admit_snapshot_read(epoch, *next, kind, kPageBytes)) {
                    break;
                }
            }
            if (pages < 2) {
                return false;
            }
            const auto offset = page_offset(ref.id);
            if (!offset ||
                !impl_->main.read(*offset, std::as_writable_bytes(std::span{window}.first(pages)))) {
                batching = false;
                return false;
            }
            first = ordinal;
            count = pages;
            return true;
        } catch (const std::bad_alloc&) {
            batching = false;
            return false;
        }
    };

    return read_checked_overflow_into(
        index, 0, output,
        [&](PageRef ref, std::uint32_t ordinal, PageImage& scratch) -> Result<std::span<const std::byte>> {
            if (auto admitted = admission(ref, scratch.size()); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            if (!(ordinal >= first && ordinal - first < count) && !prepare(ordinal, ref)) {
                return read_snapshot_overflow_chunk(epoch, ref, index.owner(), ordinal, scratch);
            }
            if (auto admitted = admit_snapshot_read(epoch, ref, kind, kPageBytes); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            const auto& image = window[ordinal - first];
            auto envelope = require_page_kind(decode_main_page(epoch.anchor(), ref, image), kind);
            if (!envelope) {
                return std::unexpected(std::move(envelope.error()));
            }
            const auto body = std::span{image}.subspan(kPageHeaderBytes, envelope->payload_size);
            return OverflowIndexView::open_chunk_body(body, ref, epoch.anchor().identity, index.owner(),
                                                      ordinal);
        });
}

/// Check the pin budget and cache role, then install a verified miss before eviction.
Result<PagePin> File::pin_page(PageRef ref, PageKind kind) try {
    auto current = anchor();
    if (!current) {
        return std::unexpected(std::move(current.error()));
    }
    if (!valid_ref(*current, ref)) {
        return page_error(ErrorCode::invalid_argument, "invalid paged page pin reference");
    }
    auto& state = *impl_;
    if (kind != PageKind::reserve && std::ranges::binary_search(credits(state.roots), ref.id)) {
        return page_error(ErrorCode::corruption, "paged content cannot reference a Reserve credit");
    }
    if (state.pin_budget &&
        state.pin_budget->active.load(std::memory_order_relaxed) >= state.limits.cache_pins) {
        return page_error(ErrorCode::busy, "paged page pin budget exhausted");
    }
    const auto hit = state.cached(ref);
    if (hit != state.cache.end()) {
        if (hit->kind != kind) {
            return page_error(ErrorCode::corruption, "paged page role mismatch");
        }
        state.cache.splice(state.cache.end(), state.cache, hit);
        return PagePin{hit->image, state.pin_budget};
    }

    auto victim = state.cache.end();
    if (state.cache.size() == state.limits.cache_frames) {
        // Only serialized pin_page calls can add image owners. Concurrent pin
        // releases can only make additional entries eligible for eviction.
        victim =
            std::ranges::find_if(state.cache, [](const auto& entry) { return entry.image.use_count() == 1; });
        if (victim == state.cache.end()) {
            return page_error(ErrorCode::busy, "all paged page cache frames are pinned");
        }
    }
    auto image = std::make_shared_for_overwrite<PageImage>();
    if (auto read = read_typed_main_page(state.main, *current, ref, kind, *image); !read) {
        return std::unexpected(std::move(read.error()));
    }
    if (!state.pin_budget) {
        state.pin_budget = std::make_shared<PagePin::Budget>();
    }
    // Install only after a checked read and successful allocation. If either
    // fails, the previously selected victim remains resident.
    state.insert_cached({ref, kind, std::move(image)}, victim);
    return PagePin{state.cache.back().image, state.pin_budget};
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "insufficient memory for paged page cache");
}

/// Validate successor images and credits before arming and durably installing the WAL.
template <CommitImageRead Read, CommitImageWindow Window>
Result<void>
File::Impl::commit_source(const Anchor& target, std::uint64_t image_count, const Read& read,
                          const Window& window, std::span<const PageImage> live_images,
                          std::size_t window_frames, std::unique_lock<std::shared_mutex>* read_gate,
                          std::span<std::byte> replay_scratch, const ReclamationSelection* selection,
                          StagedPageImages* consuming) try {
    auto& state = *this;
    if (state.poisoned) {
        return page_error(ErrorCode::indeterminate, "paged file must be reopened");
    }
    if (read_gate && !read_gate->owns_lock()) {
        return page_error(ErrorCode::invalid_argument, "paged commit read gate is not held");
    }
    const auto base = state.current;
    if (base.generation == std::numeric_limits<std::uint64_t>::max() ||
        target.generation != base.generation + 1 || target.identity != base.identity) {
        return page_error(ErrorCode::conflict, "paged commit descriptor is not the next generation");
    }
    if (uses_allocation_ledgers(state.roots)) {
        return page_error(ErrorCode::unsupported, "paged allocator ledgers are outside this profile");
    }
    if (target.high_water < base.high_water || image_count < target.high_water - base.high_water) {
        return page_error(ErrorCode::invalid_argument, "paged commit cannot omit its new tail");
    }
    WalHeader header{base, target, image_count};
    const auto physical_extent = main_extent(target.high_water);
    const auto log_extent = wal_extent(header.frame_count);
    if (!physical_extent || !log_extent || *physical_extent > state.limits.main_bytes ||
        *log_extent > state.limits.wal_bytes) {
        return page_error(ErrorCode::limit, "paged commit exceeds configured extent");
    }
    auto log_header = encode_wal_header(header);
    if (!log_header) {
        return std::unexpected(log_header.error());
    }
    const auto anchor_bytes = encode_anchor(target);
    if (!anchor_bytes) {
        return std::unexpected(anchor_bytes.error());
    }

    const auto cow_threshold = state.limits.cow_frame_threshold();
    const auto cow_candidate = cow_threshold && image_count >= *cow_threshold;
    const auto sealed_candidate =
        state.limits.enable_tail_intent && image_count >= state.limits.tail_intent_min_frames;
    const auto fresh_candidate =
        target.mode == AnchorMode::alternating && target.root.id == target.high_water &&
        image_count == target.high_water - base.high_water && state.roots.credit_count == 0;
    const auto deferred_candidate = fresh_candidate && image_count <= state.limits.deferred_frame_limit();
    const auto intent_candidate =
        !deferred_candidate && fresh_candidate && (cow_candidate || sealed_candidate);
    if (deferred_candidate) {
        header.publication = WalPublication::deferred_home;
    }
    const auto intent_mode = cow_candidate ? WalPublication::cow_intent : WalPublication::tail_intent;
    WalHeaderImage intent_header_bytes{};
    TailDigest intent_digest;
    if (intent_candidate) {
        auto prepared_header = header;
        prepared_header.publication = intent_mode;
        const auto encoded = encode_wal_header(prepared_header);
        if (!encoded) {
            return std::unexpected(encoded.error());
        }
        intent_header_bytes = *encoded;
        intent_digest.ordered_crc = detail::storage_crc32c(intent_header_bytes);
    }
    auto locations = intent_candidate
                         ? locate_commit_frames<true>(header, read, window, window_frames, intent_digest)
                         : locate_commit_frames<false>(header, read, window, window_frames, intent_digest);
    if (!locations) {
        return std::unexpected(locations.error());
    }
    const auto retired = reused_root(header, state.roots);
    std::array<std::uint64_t, kRootCreditLimit> credit_scratch{};
    const auto consumed = consumed_credits(*locations, retired, credit_scratch);
    if (auto checked = verify_consumed_credits(state.roots, consumed, ErrorCode::invalid_argument);
        !checked) {
        return checked;
    }
    if (auto checked = verify_reserve_pages(state.main, base, credits(state.roots)); !checked) {
        return checked;
    }
    const auto target_roots =
        read_boundary(target, [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) -> Result<PageHeader> {
            const auto frame = wal_overlay_frame(header, *locations, ref);
            if (!frame) {
                return std::unexpected(frame.error());
            }
            if (!*frame) {
                return read_main_page(state.main, base, ref, bytes);
            }
            const auto ordinal = **frame;
            if (ordinal >= image_count) {
                return page_error(ErrorCode::corruption, "paged target root exceeds frame extent");
            }
            const auto image = read(ordinal, bytes);
            if (!image) {
                return std::unexpected(image.error());
            }
            if (image->data() != bytes.data()) {
                std::ranges::copy(*image, bytes.begin());
            }
            const auto page = decode_page(bytes);
            if (!page || page->ref != ref) {
                return page_error(ErrorCode::corruption, "paged target root incarnation mismatch");
            }
            return page;
        });
    if (!target_roots) {
        return std::unexpected(target_roots.error());
    }
    if (!locations->reclaimed().empty() && !state.reclamation_participants_clear()) {
        return page_error(ErrorCode::busy, "paged reclamation is blocked by an older reader");
    }
    Result<void> allocation;
    if (locations->reclaimed().empty()) {
        allocation = verify_target_credits(state.roots, *target_roots, consumed, locations->reserved(),
                                           ErrorCode::invalid_argument);
    } else if (selection && selection->matches(state, base, state.roots, locations->reclaimed())) {
        allocation =
            admit_reclamation(header, state.roots, *target_roots, *locations, ErrorCode::invalid_argument);
    } else {
        allocation = verify_reclamation(state.main, header, state.roots, *target_roots, *locations,
                                        ErrorCode::invalid_argument);
    }
    if (!allocation) {
        return allocation;
    }
    if (auto checked = verify_root_transition(header, *target_roots, retired, ErrorCode::invalid_argument);
        !checked) {
        return checked;
    }
    if (!retired.is_null() && state.reusable_root_destination() != target.root) {
        return page_error(ErrorCode::busy, "paged RootSet predecessor is still retained");
    }

    std::shared_ptr<const RootEpoch> target_epoch;
    if (state.epochs) {
        auto prepared = state.epochs->register_epoch(target, *target_roots);
        if (!prepared) {
            return std::unexpected(std::move(prepared.error()));
        }
        target_epoch = std::move(*prepared);
    }

    // The original full-image quota, ordered images and RootSet transitions are already admitted.
    const auto reused = locations->reused();
    const auto fresh_roles = intent_digest.admissible_roles && reused.empty() &&
                             locations->reserved().empty() && locations->reclaimed().empty() &&
                             target_roots->credit_count == 0;
    const auto metadata_intent = intent_candidate && fresh_roles;
    const auto defer_home = deferred_candidate && fresh_roles;
    WalFooterImage intent_footer{};
    TailCommitSealImage intent_seal{};
    // Include forced settlement of an older prefix. The writer owns both observation scopes
    // while the read gate is open. They detach on every exit, including a rejected preflight.
    CommitMetrics sample{};
    const bool observe = state.limits.collect_commit_metrics;
    std::optional<NativeFile::WriteObservation> observation;
    const auto started = observe ? CommitClock::now() : CommitClock::time_point{};
    if (observe) {
        observation.emplace(state.main, state.wal, sample);
        sample.generation = target.generation;
        sample.frames = image_count;
        sample.prior_records = state.retained_wal_records;
        sample.prior_wal_bytes = state.retained_wal_bytes;
        if (!metadata_intent && !defer_home) {
            if (!cow_threshold && !state.limits.enable_tail_intent &&
                !state.limits.defer_small_checkpoint()) {
                sample.fallback = CommitFallback::no_preference;
            } else if (target.mode != AnchorMode::alternating) {
                sample.fallback = CommitFallback::anchor_mode;
            } else if (target.root.id != target.high_water ||
                       image_count != target.high_water - base.high_water) {
                sample.fallback = CommitFallback::non_fresh_tail;
            } else if (state.roots.credit_count != 0) {
                sample.fallback = CommitFallback::predecessor_credits;
            } else {
                sample.fallback = !deferred_candidate && !intent_candidate ? CommitFallback::frame_threshold
                                                                           : CommitFallback::page_roles;
            }
        }
    }
    // Both pre-arm guards discharge the same debt. A successful call clears the prefix and pending
    // flag, so its elapsed interval belongs to at most one guard within this publication.
    const auto retire_prior = [&](CommitRetirement reason) -> Result<void> {
        if (!observe) {
            return state.retire_prefix();
        }
        sample.retirement = reason;
        const auto start = CommitClock::now();
        auto settled = state.retire_prefix();
        sample.retirement_ns = elapsed_ns(start);
        return settled;
    };
    if (metadata_intent) {
        // A metadata-only intent needs an independently durable base before it can arm.
        if (state.deferred_base) {
            const auto reason = state.retirement_pending ? CommitRetirement::pending_retirement
                                                         : CommitRetirement::incompatible_successor;
            if (auto checkpointed = retire_prior(reason); !checkpointed) {
                return checkpointed;
            }
        }
        // This profile can truncate a provisional append only under the exact stable base authority.
        const auto expected_base_extent = main_extent(base.high_water);
        const auto actual_base_extent = state.main.size();
        if (!actual_base_extent) {
            return std::unexpected(actual_base_extent.error());
        }
        if (!expected_base_extent || *actual_base_extent != *expected_base_extent) {
            return page_error(ErrorCode::corruption, "paged tail intent base extent differs from its anchor");
        }
        const auto anchors = read_anchors(state.main);
        if (!anchors) {
            return std::unexpected(anchors.error());
        }
        const auto checked_base = checked_intent_base(state.main, *anchors, base);
        if (!checked_base) {
            return std::unexpected(checked_base.error());
        }
        if (*checked_base != state.roots) {
            return page_error(ErrorCode::corruption, "paged tail intent base RootSet differs from its owner");
        }
        header.publication = intent_mode;
        log_header = intent_header_bytes;
        const auto footer = encode_wal_footer({target.generation, image_count, intent_digest.ordered_crc});
        if (!footer) {
            return std::unexpected(footer.error());
        }
        intent_footer = *footer;
        if (header.tail_intent()) {
            intent_seal =
                encode_tail_commit_seal(header, *log_header, intent_footer, intent_digest.ordered_crc);
        }
    } else {
        // A consuming transfer also owns a frozen sequence until the last WAL byte is sent.
        // Borrow it only for framing. Installation after release must still read checked redo.
        if (consuming && image_count <= kCompactWalMaxFrames) {
            prepare_compact_wal(header, *locations,
                                consuming->resident_window(0, static_cast<std::size_t>(image_count)));
        } else {
            prepare_compact_wal(header, *locations, live_images);
        }
    }
    const auto stored = wal_stored_extent(header);
    if (!stored) {
        return std::unexpected(stored.error());
    }
    const auto stored_log_extent = *stored;
    const auto prefix_cap = std::min(state.limits.wal_bytes, kRetainedWalBytes);
    const auto retain_installed =
        !metadata_intent && (state.limits.retain_small_redo || state.limits.defer_small_checkpoint()) &&
        target.mode == AnchorMode::alternating && *log_extent <= prefix_cap &&
        retained_wal_extent(stored_log_extent) <= prefix_cap && consumed.empty() &&
        locations->reserved().empty() && locations->reclaimed().empty() &&
        (reused.empty() || (reused.size() == 1 && !retired.is_null() && reused.front() == retired.id));
    const auto retain = defer_home || retain_installed;
    const auto defer_retirement = state.limits.enable_deferred_checkpoint && !retain;
    const auto retained_extent = retain ? retained_wal_extent(stored_log_extent) : std::uint64_t{0};
    if (!metadata_intent) {
        header.publication = defer_home ? WalPublication::deferred_home
                                        : (retain ? WalPublication::retained : WalPublication::ordinary);
        if (header.compact_frame_bytes != 0 || retain) {
            log_header = encode_wal_header(header);
            if (!log_header) {
                return std::unexpected(log_header.error());
            }
        }
    }

    // Settle an existing empty sidecar's binding before any WAL mutation or reader overlap.
    if (state.pending_empty_wal_sync) {
        if (auto synced = state.wal.sync(); !synced) {
            return synced;
        }
        state.pending_empty_wal_sync = false;
    }

    // Every earlier acknowledgement has durable redo or a durable home boundary. Checkpoint
    // failure does not arm this successor. Settle the pending obligation before reusing bytes.
    // The returned cause also drives settlement. Never check prefix capacity by adding extents.
    const auto retirement = [&] {
        if (state.retirement_pending) {
            return CommitRetirement::pending_retirement;
        }
        if (state.retained_wal_records == 0) {
            return CommitRetirement::none;
        }
        if (!retain) {
            return CommitRetirement::incompatible_successor;
        }
        if (state.retained_wal_records >= kRetainedWalRecords) {
            return CommitRetirement::record_capacity;
        }
        if (state.deferred_base.has_value() != defer_home) {
            return CommitRetirement::profile_change;
        }
        if (retained_extent > prefix_cap - state.retained_wal_bytes) {
            return CommitRetirement::physical_capacity;
        }
        if (*log_extent > prefix_cap - state.retained_wal_logical_bytes) {
            return CommitRetirement::logical_capacity;
        }
        return CommitRetirement::none;
    }();
    if (retirement != CommitRetirement::none) {
        if (auto cleared = retire_prior(retirement); !cleared) {
            return cleared;
        }
    }
    std::optional<DeferredCheckpointBase> initial_deferred;
    if (defer_home && !state.deferred_base) {
        const auto expected = main_extent(base.high_water);
        const auto actual = state.main.size();
        if (!actual) {
            return std::unexpected(actual.error());
        }
        if (!expected || *actual != *expected) {
            return page_error(ErrorCode::corruption,
                              "deferred paged WAL base extent differs from its anchor");
        }
        const auto anchors = read_anchors(state.main);
        if (!anchors) {
            return std::unexpected(anchors.error());
        }
        const auto checked_base = checked_intent_base(state.main, *anchors, base);
        if (!checked_base) {
            return std::unexpected(checked_base.error());
        }
        if (*checked_base != state.roots) {
            return page_error(ErrorCode::corruption, "deferred paged WAL base differs from its owner");
        }
        initial_deferred = deferred_checkpoint_base(base, state.roots);
    }
    locations->record_offset = state.retained_wal_bytes;

    // The existing retirement check proves that no retained reader can name an overwritten
    // predecessor. Other reused destinations remain under exclusive file access.
    bool overlap =
        read_gate && state.epochs && state.current_epoch && consumed.empty() &&
        locations->reclaimed().empty() &&
        (reused.empty() || (reused.size() == 1 && !retired.is_null() && reused.front() == retired.id));
    if (overlap && !reused.empty()) {
        try {
            overlap = verify_previous_root_page(state.main, base, state.roots).has_value();
        } catch (const std::bad_alloc&) {
            // Optional proof failure leaves the ordinary exclusive transport in charge.
            overlap = false;
        }
        if (overlap) {
            state.transport_retired = retired;
        }
    }
    if (!overlap) {
        state.poisoned = true;
    }

    const auto transport = [&]() -> Result<void> {
        if (metadata_intent) {
            return state.install_tail_intent(header, *log_header, intent_footer, intent_seal,
                                             intent_digest.ordered_crc, *anchor_bytes, read, window,
                                             window_frames, !defer_retirement, consuming);
        }
        if (locations->record_offset == 0) {
            if (auto cleared = state.wal.resize(0); !cleared) {
                return cleared;
            }
        }
        if (auto written = state.wal.write(locations->record_offset, *log_header); !written) {
            return written;
        }
        auto checksum =
            header.compact_frame_bytes != 0
                ? write_commit_frames<true>(state.wal, header, *locations, *log_header, window, window_frames)
                : write_commit_frames<false>(state.wal, header, *locations, *log_header, window,
                                             window_frames);
        if (!checksum) {
            return std::unexpected(std::move(checksum.error()));
        }
        const auto footer = encode_wal_footer({target.generation, header.frame_count, *checksum});
        if (!footer) {
            return std::unexpected(footer.error());
        }
        if (auto written =
                state.wal.write(locations->record_offset + stored_log_extent - kWalFooterBytes, *footer);
            !written) {
            return written;
        }
        if (retain) {
            // A successor starts only after the aligned, zero-filled end of this synchronized record.
            if (auto padded = state.wal.resize(locations->record_offset + retained_extent); !padded) {
                return padded;
            }
        }
        // The entire ordered record and padding have been transferred. Installation of this
        // staged source reads the actual synchronized WAL using its separately owned scratch.
        if (consuming) {
            consuming->impl_->release_payload();
        }
        if (auto synced = state.wal.sync(); !synced) {
            return synced;
        }
        if (defer_home) {
            return live_images.empty()
                       ? apply_wal_frames(state.main, state.wal, header, *locations, replay_scratch)
                       : apply_commit_frames(state.main, header, *locations, live_images);
        }
        return state.install_physical(header, *locations, *anchor_bytes,
                                      static_cast<std::size_t>(target.generation % 2), target.mode,
                                      live_images, replay_scratch, !retain && !defer_retirement);
    };
    auto installed = [&]() -> Result<void> {
        const CommitReadOverlap window_scope(overlap ? read_gate : nullptr, observe ? &sample : nullptr);
        try {
            return transport();
        } catch (const std::bad_alloc&) {
            // The armed phase has a local outcome, even while the old root remains readable.
            return std::unexpected(Error{ErrorCode::indeterminate, {}});
        }
    }();
    state.transport_retired = {};
    if (!installed) {
        state.poisoned = true;
        return indeterminate(std::move(installed.error()));
    }
    if (retain) {
        ++state.retained_wal_records;
        state.retained_wal_bytes += retained_extent;
        state.retained_wal_logical_bytes += *log_extent;
    }
    if (initial_deferred) {
        state.deferred_base = initial_deferred;
    }
    if (defer_retirement) {
        // The full home barrier succeeded. Before releasing the gate, record the mandatory
        // retirement of this exact installed record. Every later arm settles it first.
        state.retirement_pending = true;
    }
    state.adopt(target, *target_roots, *locations, std::move(target_epoch));
    if (observe) {
        sample.protocol = publication_protocol(header.publication);
        sample.deferred_retirement = defer_retirement;
        sample.read_overlap = overlap;
        sample.publication_ns = elapsed_ns(started);
        state.last_commit = sample;
    }
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{poisoned ? ErrorCode::indeterminate : ErrorCode::limit, {}});
}

Result<void> File::Impl::commit_resident(const Anchor& target, std::span<const PageImage> images,
                                         std::unique_lock<std::shared_mutex>* read_gate,
                                         const ReclamationSelection* selection) {
    const auto read =
        [&](std::uint64_t ordinal,
            std::span<std::byte, kPageBytes>) -> Result<std::span<const std::byte, kPageBytes>> {
        return std::span<const std::byte, kPageBytes>{images[static_cast<std::size_t>(ordinal)]};
    };
    const auto window = [&](std::uint64_t first, std::size_t count) -> Result<CommitWindow> {
        return CommitWindow{images.subspan(static_cast<std::size_t>(first), count), true};
    };
    return commit_source(target, images.size(), read, window, images, kCommitFrames, read_gate, {},
                         selection);
}

Result<void> File::commit(const Anchor& target, std::span<const PageImage> images,
                          std::unique_lock<std::shared_mutex>* read_gate) {
    return impl_->commit_resident(target, images, read_gate);
}

Result<void> File::commit(const Anchor& target, const StagedPageImages& images,
                          std::unique_lock<std::shared_mutex>* read_gate) {
    return commit_staged(target, images, read_gate, nullptr);
}

Result<void> File::commit(const Anchor& target, StagedPageImages&& images,
                          std::unique_lock<std::shared_mutex>* read_gate) {
    return commit_staged(target, images, read_gate, &images);
}

Result<void> File::commit_staged(const Anchor& target, const StagedPageImages& images,
                                 std::unique_lock<std::shared_mutex>* read_gate,
                                 StagedPageImages* consuming) {
    if (!images.impl_) {
        return page_error(ErrorCode::closed, "staged page owner is closed");
    }
    const auto read =
        [&](std::uint64_t ordinal,
            std::span<std::byte, kPageBytes> scratch) -> Result<std::span<const std::byte, kPageBytes>> {
        if (auto loaded = images.read(ordinal, scratch); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return std::span<const std::byte, kPageBytes>{scratch};
    };
    // Admission remains in commit_source. Choose only the speculative transfer capacity here.
    std::unique_ptr<PageImage[]> transport;
    auto transfer = std::span<PageImage>{images.impl_->transfer};
    std::span<std::byte> replay_scratch;
    const auto reserve = [&](std::size_t pages, std::size_t frames) {
        try {
            transport = std::make_unique_for_overwrite<PageImage[]>(pages);
            const auto buffer = std::span<PageImage>{transport.get(), pages};
            transfer = buffer.first(frames);
            replay_scratch = std::as_writable_bytes(buffer).first(kLargeStagedCommitFrames * kWalFrameBytes);
        } catch (const std::bad_alloc&) {
            // Optional scratch preserves the next smaller admission and its first failure.
        }
    };
    const auto threshold = impl_->limits.cow_frame_threshold();
    if (threshold && images.size() >= std::max(*threshold, Limits::kLargeCowCommitMinFrames) &&
        target.mode == AnchorMode::alternating && target.root.id == target.high_water &&
        target.high_water >= images.size() &&
        target.high_water - images.size() == impl_->current.high_water) {
        reserve(kLargeCowTransferPages, kLargeCowTransferPages);
    }
    if (!transport && images.size() >= kLargeStagedCommitThreshold) {
        reserve(kLargeTransferPages, kLargeStagedCommitFrames);
    }
    const auto window = [&](std::uint64_t first, std::size_t count) -> Result<CommitWindow> {
        if (const auto resident = images.resident_window(first, count); !resident.empty()) {
            return CommitWindow{resident, true};
        }
        const auto pages = transfer.first(count);
        if (auto loaded = images.read(first, std::as_writable_bytes(pages)); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return CommitWindow{pages, false};
    };
    auto result = impl_->commit_source(target, images.size(), read, window, {}, transfer.size(), read_gate,
                                       replay_scratch, nullptr, consuming);
    if (consuming && !images.impl_->file) {
        // Every callback and temporary borrowed window is quiescent. Close the consumed wrapper.
        consuming->impl_.reset();
    }
    return result;
}

} // namespace glifistore::storage::paged
