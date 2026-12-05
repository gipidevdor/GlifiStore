// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/file.hpp"

#include "storage/paged/replay.hpp"
#include "storage/snapshot_checksum.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <concepts>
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

namespace glifistore::storage::paged {
namespace {

using vfs::detail::NativeFile;
using Anchors = std::array<std::optional<Anchor>, 2>;
constexpr std::size_t kMaxCacheFrames = 64U * 1024U * 1024U / kPageBytes;
constexpr std::size_t kMaxCachePins = 4096;
constexpr std::size_t kSmallCacheFrames = 16;

/// Bound physical file, WAL, cache frame and pin capacities before opening.
[[nodiscard]] Result<void> admit_owner(Limits limits) {
    if (limits.main_bytes < kDataOffset || limits.main_bytes > kMaxFileOffset || limits.wal_bytes == 0 ||
        limits.wal_bytes > kMaxFileOffset || limits.cache_frames == 0 ||
        limits.cache_frames > kMaxCacheFrames || limits.cache_pins == 0 ||
        limits.cache_pins > kMaxCachePins) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid paged file limits"});
    }
    return {};
}

/// Admit only nonzero page coordinates within the current root's extent and generation.
bool valid_page_ref(const Anchor& current, PageRef ref) noexcept {
    return ref.id != 0 && ref.id <= current.high_water && ref.birth != 0 && ref.birth <= current.generation;
}

/// Preserve the chosen read outcome if optional diagnostic text cannot allocate.
[[nodiscard]] std::unexpected<Error> page_error(ErrorCode code, std::string_view message) noexcept {
    try {
        return std::unexpected(Error{code, std::string{message}});
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{code, {}});
    }
}

/// Read a checked main page and reject an unexpected role.
[[nodiscard]] Result<void> read_typed_main_page(const NativeFile& main, const Anchor& current, PageRef ref,
                                                PageKind kind, std::span<std::byte, kPageBytes> image) {
    auto page = read_main_page(main, current, ref, image);
    if (!page) {
        return std::unexpected(std::move(page.error()));
    }
    if (page->kind != kind) {
        return page_error(ErrorCode::corruption, "paged page role mismatch");
    }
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
    requires requires(Read& read, PageRef ref, std::span<std::byte, kPageBytes> bytes) {
        { read(ref, bytes) } -> std::same_as<Result<PageHeader>>;
    }
[[nodiscard]] Result<RootSet> read_boundary(const Anchor& anchor, Read&& read) {
    if (anchor.generation == 0) {
        return RootSet{};
    }
    PageImage bytes;
    const auto root_page = read(anchor.root, bytes);
    if (!root_page) {
        return std::unexpected(root_page.error());
    }
    auto roots = decode_root_set(bytes, anchor);
    if (!roots) {
        return std::unexpected(std::move(roots.error()));
    }
    const std::array roles{std::pair{roots->catalog, PageKind::catalog},
                           std::pair{roots->reusable, PageKind::reusable},
                           std::pair{roots->retirement, PageKind::retirement}};
    for (const auto& [ref, kind] : roles) {
        if (!ref.is_null()) {
            const auto page = read(ref, bytes);
            if (!page) {
                return std::unexpected(page.error());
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

/// Verify that credits outside the overwritten set still name canonical Reserve pages.
[[nodiscard]] Result<void> verify_reserve_pages(const NativeFile& main, const Anchor& owner,
                                                std::span<const std::uint64_t> reserved,
                                                std::span<const std::uint64_t> overwritten = {}) {
    PageImage bytes;
    for (const auto id : reserved) {
        // A complete WAL can already have replaced this preimage during installation.
        if (std::ranges::binary_search(overwritten, id)) {
            continue;
        }
        const auto offset = page_offset(id);
        if (!offset) {
            return std::unexpected(offset.error());
        }
        if (auto read = main.read(*offset, bytes); !read) {
            return read;
        }
        const auto page = decode_page(bytes);
        if (!page || page->kind != PageKind::reserve || page->identity != owner.identity ||
            page->ref.id != id || !valid_page_ref(owner, page->ref)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged credit has no canonical Reserve page"});
        }
    }
    return {};
}

/// Require all overwritten old pages to belong to the base credit set.
[[nodiscard]] Result<void> verify_consumed_credits(const RootSet& base, const WalFrameLocations& locations,
                                                   ErrorCode error) {
    if (!std::ranges::includes(credits(base), locations.reused())) {
        return std::unexpected(Error{error, "paged old frame is outside the base credit set"});
    }
    return {};
}

/// Check the target credit sequence after removing consumed entries and appending fresh ones.
[[nodiscard]] Result<void> verify_target_credits(const RootSet& base, const RootSet& target,
                                                 const WalFrameLocations& locations, ErrorCode error) {
    if (uses_allocation_ledgers(target)) {
        return std::unexpected(
            Error{ErrorCode::unsupported, "paged allocator ledgers are outside this profile"});
    }
    const auto consumed = locations.reused();
    const auto fresh = locations.reserved();
    const auto next = credits(target);
    const auto mismatch = [&] {
        return std::unexpected(Error{error, "paged target credits differ from the checked Reserve frames"});
    };
    if (next.size() + consumed.size() != base.credit_count + fresh.size()) {
        return mismatch();
    }
    std::size_t written = 0;
    for (const auto id : credits(base)) {
        if (!std::ranges::binary_search(consumed, id) && next[written++] != id) {
            return mismatch();
        }
    }
    if (!std::ranges::equal(next.subspan(written), fresh)) {
        return mismatch();
    }
    return {};
}

/// Inspect ordered frame destinations and record reused and newly reserved addresses.
[[nodiscard]] Result<WalFrameLocations> locate_commit_frames(const WalHeader& header,
                                                             std::span<const PageImage> images) {
    WalFrameLocations locations{};
    std::uint64_t previous = 0;
    auto covered_tail = header.base.high_water;
    for (const auto& image : images) {
        const auto page = decode_page(image);
        if (!page || page->identity != header.target.identity ||
            page->ref.birth != header.target.generation || page->ref.id <= previous ||
            page->ref.id > header.target.high_water) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "invalid or unordered paged commit image"});
        }
        const auto id = page->ref.id;
        previous = id;
        const auto reserve = page->kind == PageKind::reserve;
        if (id <= header.base.high_water) {
            if (reserve || locations.reused_count == locations.reused_ids.size()) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "invalid paged reused commit image"});
            }
            locations.reused_ids[locations.reused_count++] = id;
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
    }
    if (covered_tail != header.target.high_water) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "paged commit does not cover its tail"});
    }
    return locations;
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

} // namespace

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
std::span<const std::byte> PagePin::bytes() const noexcept {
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
    Anchor current;
    RootSet roots;
    Limits limits;
    bool poisoned = false;
    Cache cache;
    std::map<PageRef, Cache::iterator, RefLess> cache_index;
    std::shared_ptr<PagePin::Budget> pin_budget;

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
    void unpublish_reused(std::span<const std::uint64_t> ids) {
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

    /// Apply redo, synchronize both anchors and retire the WAL before adopting the root.
    [[nodiscard]] Result<void> install(const WalHeader& header, const RootSet& target_roots,
                                       const WalFrameLocations& locations, const PageImage& anchor_bytes,
                                       std::size_t first_slot) {
        if (auto applied = apply_wal_frames(main, wal, header); !applied) {
            return indeterminate(std::move(applied.error()));
        }
        for (const auto slot : {first_slot, 1 - first_slot}) {
            if (auto written = main.write(slot * kPageBytes, anchor_bytes); !written) {
                return indeterminate(std::move(written.error()));
            }
            if (auto synced = main.sync(); !synced) {
                return indeterminate(std::move(synced.error()));
            }
        }
        if (auto cleared = wal.resize(0); !cleared) {
            return indeterminate(std::move(cleared.error()));
        }
        if (auto synced = wal.sync(); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        // Unpublish the old addresses from the cache without changing issued pins.
        unpublish_reused(locations.reused());
        current = header.target;
        roots = target_roots;
        poisoned = false;
        return {};
    }

    /// Bind redo to the admitted anchors and validate the target boundary before installation.
    [[nodiscard]] Result<void> recover(const Anchors& anchors, const WalHeader& header,
                                       const WalFrameLocations& locations, std::uint64_t physical_bytes,
                                       const std::filesystem::path& path) {
        const auto bound = [&](const std::optional<Anchor>& root) {
            return !root || *root == header.base || *root == header.target;
        };
        if (!bound(anchors.front()) || !bound(anchors.back())) {
            return std::unexpected(Error{ErrorCode::corruption, "paged WAL and main anchors disagree"});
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
        if (uses_allocation_ledgers(*base_roots)) {
            return std::unexpected(
                Error{ErrorCode::unsupported, "paged allocator ledgers are outside this profile"});
        }
        if (auto checked = verify_consumed_credits(*base_roots, locations, ErrorCode::corruption); !checked) {
            return checked;
        }
        if (auto checked = verify_reserve_pages(main, header.base, credits(*base_roots), locations.reused());
            !checked) {
            return checked;
        }
        const auto target_roots =
            read_boundary(header.target, [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) {
                return read_wal_overlay_page(main, wal, header, locations, ref, bytes);
            });
        if (!target_roots) {
            return std::unexpected(target_roots.error());
        }
        if (auto checked =
                verify_target_credits(*base_roots, *target_roots, locations, ErrorCode::corruption);
            !checked) {
            return checked;
        }

        const auto anchor_bytes = encode_anchor(header.target);
        if (!anchor_bytes) {
            return std::unexpected(anchor_bytes.error());
        }
        auto first_slot = static_cast<std::size_t>(header.target.generation % 2);
        if (!anchors.front()) {
            first_slot = 0;
        } else if (!anchors.back()) {
            first_slot = 1;
        } else if (*anchors.front() != *anchors.back()) {
            // Retain the already installed target while rebuilding the peer.
            first_slot = *anchors.front() == header.target ? 1 : 0;
        }
        poisoned = true;
        if (auto synced = bind_wal(wal, path, true); !synced) {
            return indeterminate(std::move(synced.error()));
        }
        return install(header, *target_roots, locations, *anchor_bytes, first_slot);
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
        return std::unexpected(Error{ErrorCode::invalid_argument, "paged main path is empty"});
    }
    const Anchor initial{0, 0, identity, {}};
    const auto anchors = encode_anchor(initial);
    if (!anchors) {
        return std::unexpected(anchors.error());
    }

    bool published = false;
    try {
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
        const auto staged = path.parent_path() / (".glifistore-paged-stage-" + std::to_string(identity.low) +
                                                  "-" + std::to_string(identity.high));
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
        return std::unexpected(Error{published ? ErrorCode::indeterminate : ErrorCode::limit,
                                     "insufficient memory to create paged file owner"});
    }
}

/// Acquire the existing file, admit its root boundary and reconcile any bound WAL.
Result<std::unique_ptr<File>> File::open(const std::filesystem::path& path, Limits limits) {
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
        if (scan->state == WalState::complete) {
            if (auto recovered = state.recover(*anchors, *scan->header, scan->locations, *extent, wal_path);
                !recovered) {
                return std::unexpected(std::move(recovered.error()));
            }
            return result;
        }

        if (!anchors->front() || anchors->front() != anchors->back() ||
            (scan->header && scan->header->base != *anchors->front())) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged clean or incomplete WAL anchors disagree"});
        }
        const auto selected = *anchors->front();
        if (const auto expected = main_extent(selected.high_water); !expected || *expected != *extent) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged stable main extent does not match anchor"});
        }
        const auto roots = read_main_boundary(state.main, selected);
        if (!roots) {
            return std::unexpected(roots.error());
        }
        if (auto checked = verify_reserve_pages(state.main, selected, credits(*roots)); !checked) {
            return std::unexpected(std::move(checked.error()));
        }
        if (scan->state == WalState::incomplete) {
            if (auto cleared = state.wal.resize(0); !cleared) {
                return std::unexpected(std::move(cleared.error()));
            }
        }
        if (auto bound = bind_wal(state.wal, wal_path, *wal_open); !bound) {
            return std::unexpected(std::move(bound.error()));
        }
        state.current = selected;
        state.roots = *roots;
        return result;
    } catch (const std::bad_alloc&) {
        const auto code = result && result->impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit;
        return std::unexpected(Error{code, "insufficient memory to open paged file owner"});
    }
}

/// Return the current anchor only while the owner remains determinate.
Result<Anchor> File::anchor() const {
    if (impl_->poisoned) {
        return page_error(ErrorCode::indeterminate, "paged file must be reopened");
    }
    return impl_->current;
}

/// Return the roots paired with the current healthy anchor.
Result<RootSet> File::root_set() const {
    if (impl_->poisoned) {
        return std::unexpected(Error{ErrorCode::indeterminate, "paged file must be reopened"});
    }
    return impl_->roots;
}

/// Verify ownership, extent and role in scratch before copying to the caller.
Result<void> File::read_page(PageRef ref, PageKind kind, std::span<std::byte> destination) const {
    auto current = anchor();
    if (!current) {
        return std::unexpected(std::move(current.error()));
    }
    if (destination.size() != kPageBytes || !valid_page_ref(*current, ref)) {
        return page_error(ErrorCode::invalid_argument, "invalid paged page read arguments");
    }
    if (kind != PageKind::reserve && std::ranges::binary_search(credits(impl_->roots), ref.id)) {
        return page_error(ErrorCode::corruption, "paged content cannot reference a Reserve credit");
    }
    PageImage bytes;
    if (auto read = read_typed_main_page(impl_->main, *current, ref, kind, bytes); !read) {
        return read;
    }
    std::ranges::copy(bytes, destination.begin());
    return {};
}

/// Check the pin budget and cache role, then install a verified miss before eviction.
Result<PagePin> File::pin_page(PageRef ref, PageKind kind) try {
    auto current = anchor();
    if (!current) {
        return std::unexpected(std::move(current.error()));
    }
    if (!valid_page_ref(*current, ref)) {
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
Result<void> File::commit(const Anchor& target, std::span<const PageImage> images) try {
    auto& state = *impl_;
    if (state.poisoned) {
        return std::unexpected(Error{ErrorCode::indeterminate, "paged file must be reopened"});
    }
    const auto base = state.current;
    if (base.generation == std::numeric_limits<std::uint64_t>::max() ||
        target.generation != base.generation + 1 || target.identity != base.identity) {
        return std::unexpected(
            Error{ErrorCode::conflict, "paged commit descriptor is not the next generation"});
    }
    if (uses_allocation_ledgers(state.roots)) {
        return std::unexpected(
            Error{ErrorCode::unsupported, "paged allocator ledgers are outside this profile"});
    }
    if (target.high_water < base.high_water || images.size() < target.high_water - base.high_water) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "paged commit cannot omit its new tail"});
    }
    const WalHeader header{base, target, images.size()};
    const auto physical_extent = main_extent(target.high_water);
    const auto log_extent = wal_extent(header.frame_count);
    if (!physical_extent || !log_extent || *physical_extent > state.limits.main_bytes ||
        *log_extent > state.limits.wal_bytes) {
        return std::unexpected(Error{ErrorCode::limit, "paged commit exceeds configured extent"});
    }
    const auto log_header = encode_wal_header(header);
    if (!log_header) {
        return std::unexpected(log_header.error());
    }
    const auto anchor_bytes = encode_anchor(target);
    if (!anchor_bytes) {
        return std::unexpected(anchor_bytes.error());
    }

    const auto locations = locate_commit_frames(header, images);
    if (!locations) {
        return std::unexpected(locations.error());
    }
    if (auto checked = verify_consumed_credits(state.roots, *locations, ErrorCode::invalid_argument);
        !checked) {
        return checked;
    }
    if (auto checked = verify_reserve_pages(state.main, base, credits(state.roots)); !checked) {
        return checked;
    }
    const auto roots =
        read_boundary(target, [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) -> Result<PageHeader> {
            const auto frame = wal_overlay_frame(header, *locations, ref);
            if (!frame) {
                return std::unexpected(frame.error());
            }
            if (!*frame) {
                return read_main_page(state.main, base, ref, bytes);
            }
            const auto ordinal = **frame;
            if (ordinal >= images.size()) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged target root exceeds frame extent"});
            }
            std::ranges::copy(images[static_cast<std::size_t>(ordinal)], bytes.begin());
            const auto page = decode_page(bytes);
            if (!page || page->ref != ref) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "paged target root incarnation mismatch"});
            }
            return page;
        });
    if (!roots) {
        return std::unexpected(roots.error());
    }
    if (auto checked = verify_target_credits(state.roots, *roots, *locations, ErrorCode::invalid_argument);
        !checked) {
        return checked;
    }

    state.poisoned = true;
    if (auto cleared = state.wal.resize(0); !cleared) {
        return indeterminate(std::move(cleared.error()));
    }
    if (auto written = state.wal.write(0, *log_header); !written) {
        return indeterminate(std::move(written.error()));
    }
    detail::StorageCrc32c ordered_crc;
    ordered_crc.update(*log_header);
    std::uint64_t offset = kWalHeaderBytes;
    const auto overwritten = locations->reused();
    for (std::size_t index = 0; index < images.size(); ++index) {
        const auto id = index < overwritten.size() ? overwritten[index]
                                                   : base.high_water + (index - overwritten.size()) + 1;
        const auto frame = encode_prepared_wal_frame(images[index], {id, target.generation});
        ordered_crc.update(frame);
        if (auto written = state.wal.write(offset, frame); !written) {
            return indeterminate(std::move(written.error()));
        }
        // The admitted WAL extent bounds every frame and the final footer offset.
        offset += kWalFrameBytes;
    }
    const auto footer = encode_wal_footer({target.generation, header.frame_count, ordered_crc.checksum()});
    if (!footer) {
        return indeterminate(footer.error());
    }
    if (auto written = state.wal.write(offset, *footer); !written) {
        return indeterminate(std::move(written.error()));
    }
    if (auto synced = state.wal.sync(); !synced) {
        return indeterminate(std::move(synced.error()));
    }
    return state.install(header, *roots, *locations, *anchor_bytes,
                         static_cast<std::size_t>(target.generation % 2));
} catch (const std::bad_alloc&) {

    const auto code = impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit;
    return std::unexpected(Error{code, "insufficient memory during paged commit"});
}

} // namespace glifistore::storage::paged
