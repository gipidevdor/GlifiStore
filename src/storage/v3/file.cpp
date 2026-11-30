#include "storage/v3/file.hpp"

#include "storage/snapshot_checksum.hpp"
#include "storage/v3/replay.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <limits>
#include <new>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

namespace glifistore::storage::v3 {
namespace {

using vfs::detail::NativeFile;
using Anchors = std::array<std::optional<Anchor>, 2>;

[[nodiscard]] Result<void> admit_owner(Limits limits) {
    if (!vfs::detail::kDurableNewFileNames) {
        return std::unexpected(
            Error{ErrorCode::unsupported, "v3 requires durable no-replace file installation"});
    }
    if (limits.main_bytes < kDataOffset || limits.main_bytes > kMaxFileOffset || limits.wal_bytes == 0 ||
        limits.wal_bytes > kMaxFileOffset) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid v3 file limits"});
    }
    return {};
}

std::filesystem::path wal_name(const std::filesystem::path& main) {
    auto result = main;
    result += ".wal";
    return result;
}

std::unexpected<Error> indeterminate(Error error) {
    error.code = ErrorCode::indeterminate;
    return std::unexpected(std::move(error));
}

struct StagedName {
    const std::filesystem::path& path;
    bool owned = false;

    ~StagedName() {
        if (owned) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    }
};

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
        return std::unexpected(Error{ErrorCode::corruption, "v3 main has no valid anchor"});
    }
    return anchors;
}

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
                return std::unexpected(Error{ErrorCode::corruption, "v3 root page role mismatch"});
            }
        }
    }
    return roots;
}

[[nodiscard]] Result<RootSet> read_main_boundary(const NativeFile& file, const Anchor& anchor) {
    return read_boundary(anchor, [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) {
        return read_main_page(file, anchor, ref, bytes);
    });
}

bool append_only(const RootSet& roots) noexcept {
    return roots.reusable.is_null() && roots.retirement.is_null() && roots.credit_count == 0;
}

[[nodiscard]] Result<void> bind_wal(NativeFile& wal, const std::filesystem::path& path, bool already_open) {
    if (!already_open) {
        const auto opened = wal.open(path);
        if (!opened) {
            return std::unexpected(opened.error());
        }
        if (!*opened) {
            return std::unexpected(Error{ErrorCode::conflict, "v3 WAL appeared during open"});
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

struct File::Impl {
    NativeFile main;
    NativeFile wal;
    Anchor current;
    RootSet roots;
    Limits limits;
    bool poisoned = false;

    [[nodiscard]] Result<void> install(const WalHeader& header, const RootSet& target_roots,
                                       const PageImage& anchor_bytes, std::size_t first_slot) {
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
        current = header.target;
        roots = target_roots;
        poisoned = false;
        return {};
    }

    [[nodiscard]] Result<void> recover(const Anchors& anchors, const WalHeader& header, bool contains_reserve,
                                       std::uint64_t physical_bytes, const std::filesystem::path& path) {
        const auto bound = [&](const std::optional<Anchor>& root) {
            return !root || *root == header.base || *root == header.target;
        };
        if (!bound(anchors.front()) || !bound(anchors.back())) {
            return std::unexpected(Error{ErrorCode::corruption, "v3 WAL and main anchors disagree"});
        }
        const auto old_extent = main_extent(header.base.high_water);
        const auto new_extent = main_extent(header.target.high_water);
        if (!old_extent || !new_extent || physical_bytes < *old_extent || physical_bytes > *new_extent) {
            return std::unexpected(Error{ErrorCode::corruption, "v3 main extent cannot match redo"});
        }
        // Structural scanning has proved that every new tail ID has exactly one frame.
        if (header.frame_count != header.target.high_water - header.base.high_water) {
            return std::unexpected(
                Error{ErrorCode::unsupported, "v3 page reuse is outside this writer profile"});
        }
        if (contains_reserve) {
            return std::unexpected(
                Error{ErrorCode::unsupported, "v3 reserve frames are outside this profile"});
        }
        const auto base_roots = read_main_boundary(main, header.base);
        if (!base_roots) {
            return std::unexpected(base_roots.error());
        }
        const auto target_roots =
            read_boundary(header.target, [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) {
                return read_append_overlay_page(main, wal, header, ref, bytes);
            });
        if (!target_roots) {
            return std::unexpected(target_roots.error());
        }
        if (!append_only(*base_roots) || !append_only(*target_roots)) {
            return std::unexpected(
                Error{ErrorCode::unsupported, "v3 allocator metadata is outside this profile"});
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
        return install(header, *target_roots, *anchor_bytes, first_slot);
    }
};

File::File(ConstructionToken, std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

File::~File() = default;

Result<std::unique_ptr<File>> File::create(const std::filesystem::path& path, Identity identity,
                                           Limits limits) {
    if (auto admitted = admit_owner(limits); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    if (path.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "v3 main path is empty"});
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
            return std::unexpected(Error{ErrorCode::conflict, "v3 destination has an existing WAL"});
        }
        const auto staged = path.parent_path() / (".glifistore-v3-stage-" + std::to_string(identity.low) +
                                                  "-" + std::to_string(identity.high));
        StagedName cleanup{staged};
        const auto opened = state.main.open(staged);
        if (!opened) {
            return std::unexpected(opened.error());
        }
        if (!*opened) {
            return std::unexpected(Error{ErrorCode::busy, "v3 staging name is already owned"});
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
            return indeterminate(Error{ErrorCode::io, "v3 main installed but staging unlink failed"});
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
                                     "insufficient memory to create v3 file owner"});
    }
}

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
            return std::unexpected(Error{ErrorCode::io, "v3 main file does not exist"});
        }
        if (auto locked = state.main.lock(); !locked) {
            return std::unexpected(std::move(locked.error()));
        }
        const auto extent = state.main.size();
        if (!extent) {
            return std::unexpected(extent.error());
        }
        if (*extent < kDataOffset || *extent > kMaxFileOffset) {
            return std::unexpected(Error{ErrorCode::corruption, "invalid v3 main extent"});
        }
        if (*extent > limits.main_bytes) {
            return std::unexpected(Error{ErrorCode::limit, "v3 main exceeds configured byte quota"});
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
            if (auto recovered =
                    state.recover(*anchors, *scan->header, scan->contains_reserve, *extent, wal_path);
                !recovered) {
                return std::unexpected(std::move(recovered.error()));
            }
            return result;
        }

        if (!anchors->front() || anchors->front() != anchors->back() ||
            (scan->header && scan->header->base != *anchors->front())) {
            return std::unexpected(
                Error{ErrorCode::corruption, "v3 clean or incomplete WAL anchors disagree"});
        }
        const auto selected = *anchors->front();
        if (const auto expected = main_extent(selected.high_water); !expected || *expected != *extent) {
            return std::unexpected(
                Error{ErrorCode::corruption, "v3 stable main extent does not match anchor"});
        }
        const auto roots = read_main_boundary(state.main, selected);
        if (!roots) {
            return std::unexpected(roots.error());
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
        return std::unexpected(Error{code, "insufficient memory to open v3 file owner"});
    }
}

Result<Anchor> File::anchor() const {
    if (impl_->poisoned) {
        return std::unexpected(Error{ErrorCode::indeterminate, "v3 file must be reopened"});
    }
    return impl_->current;
}

Result<RootSet> File::root_set() const {
    if (impl_->poisoned) {
        return std::unexpected(Error{ErrorCode::indeterminate, "v3 file must be reopened"});
    }
    return impl_->roots;
}

Result<void> File::read_page(PageRef ref, PageKind kind, std::span<std::byte> destination) const {
    const auto current = anchor();
    if (!current) {
        return std::unexpected(current.error());
    }
    if (destination.size() != kPageBytes || ref.id == 0 || ref.id > current->high_water || ref.birth == 0 ||
        ref.birth > current->generation) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid v3 page read arguments"});
    }
    PageImage bytes;
    const auto page = read_main_page(impl_->main, *current, ref, bytes);
    if (!page) {
        return std::unexpected(page.error());
    }
    if (page->kind != kind) {
        return std::unexpected(Error{ErrorCode::corruption, "v3 page role mismatch"});
    }
    std::ranges::copy(bytes, destination.begin());
    return {};
}

Result<void> File::commit(const Anchor& target, std::span<const PageImage> images) try {
    auto& state = *impl_;
    if (state.poisoned) {
        return std::unexpected(Error{ErrorCode::indeterminate, "v3 file must be reopened"});
    }
    const auto base = state.current;
    if (base.generation == std::numeric_limits<std::uint64_t>::max() ||
        target.generation != base.generation + 1 || target.identity != base.identity) {
        return std::unexpected(Error{ErrorCode::conflict, "v3 commit descriptor is not the next generation"});
    }
    if (!append_only(state.roots) || target.high_water < base.high_water ||
        images.size() != target.high_water - base.high_water) {
        return std::unexpected(Error{ErrorCode::unsupported, "v3 commit requires contiguous new pages"});
    }
    const WalHeader header{base, target, images.size()};
    const auto physical_extent = main_extent(target.high_water);
    const auto log_extent = wal_extent(header.frame_count);
    if (!physical_extent || !log_extent || *physical_extent > state.limits.main_bytes ||
        *log_extent > state.limits.wal_bytes) {
        return std::unexpected(Error{ErrorCode::limit, "v3 commit exceeds configured extent"});
    }
    const auto log_header = encode_wal_header(header);
    if (!log_header) {
        return std::unexpected(log_header.error());
    }
    const auto anchor_bytes = encode_anchor(target);
    if (!anchor_bytes) {
        return std::unexpected(anchor_bytes.error());
    }

    for (std::size_t index = 0; index < images.size(); ++index) {
        const auto page = decode_page(images[index]);
        if (!page || page->ref != PageRef{base.high_water + index + 1, target.generation} ||
            page->identity != target.identity) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "invalid v3 append page image"});
        }
        if (page->kind == PageKind::reserve) {
            return std::unexpected(
                Error{ErrorCode::unsupported, "v3 reserve frames are outside this profile"});
        }
    }
    const auto roots =
        read_boundary(target, [&](PageRef ref, std::span<std::byte, kPageBytes> bytes) -> Result<PageHeader> {
            if (ref.id <= base.high_water) {
                return read_main_page(state.main, base, ref, bytes);
            }
            const auto ordinal = ref.id - base.high_water - 1;
            if (ordinal >= images.size()) {
                return std::unexpected(Error{ErrorCode::corruption, "v3 target root exceeds append extent"});
            }
            std::ranges::copy(images[static_cast<std::size_t>(ordinal)], bytes.begin());
            const auto page = decode_page(bytes);
            if (!page || page->ref != ref) {
                return std::unexpected(Error{ErrorCode::corruption, "v3 target root incarnation mismatch"});
            }
            return page;
        });
    if (!roots) {
        return std::unexpected(roots.error());
    }
    if (!append_only(*roots)) {
        return std::unexpected(
            Error{ErrorCode::unsupported, "v3 allocator metadata is outside this profile"});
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
    for (std::size_t index = 0; index < images.size(); ++index) {
        const auto frame =
            encode_prepared_wal_frame(images[index], {base.high_water + index + 1, target.generation});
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
    return state.install(header, *roots, *anchor_bytes, static_cast<std::size_t>(target.generation % 2));
} catch (const std::bad_alloc&) {

    const auto code = impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit;
    return std::unexpected(Error{code, "insufficient memory during v3 commit"});
}

} // namespace glifistore::storage::v3
