// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/reclamation_census.hpp"

#include "glifistore/core/codec.hpp"
#include "storage/crc32c.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <new>
#include <utility>

namespace glifistore::storage::paged {
namespace {

constexpr std::size_t kWordBits = std::numeric_limits<std::uint64_t>::digits;
constexpr std::uint64_t kAddressesPerBitmapPage = kPageBytes * std::numeric_limits<std::uint8_t>::digits;
constexpr std::size_t kBandOffset = sizeof(std::uint32_t);
constexpr std::size_t kRecordOffset = kBandOffset + sizeof(std::uint32_t);
constexpr std::size_t kChecksumOffset = kPageBytes - sizeof(std::uint32_t);
constexpr std::size_t kMarksPerPage = (kChecksumOffset - kRecordOffset) / sizeof(std::uint32_t);
constexpr std::uint64_t kMaxCensusPages = kMaxMaintenancePageReads / kMarksPerPage;
static_assert(kMaxMaintenancePageIds <= std::numeric_limits<std::uint32_t>::max());
static_assert(kMaxCensusPages <= std::numeric_limits<std::uint32_t>::max());

void set_bit(std::span<std::uint64_t> bitmap, std::uint64_t ordinal) noexcept {
    bitmap[ordinal / kWordBits] |= std::uint64_t{1} << (ordinal % kWordBits);
}

[[nodiscard]] std::uint32_t frame_checksum(std::span<const std::byte, kPageBytes> frame) noexcept {
    return storage::detail::storage_crc32c(frame.first<kChecksumOffset>());
}

[[nodiscard]] std::size_t collect(PageRef root, const RootSet& roots, std::uint64_t first, std::uint64_t last,
                                  std::span<const std::uint64_t> bitmap,
                                  std::span<std::uint64_t> destinations) noexcept {
    std::size_t count = 0;
    for (std::size_t word = 0; word < bitmap.size() && count < destinations.size(); ++word) {
        auto absent = ~bitmap[word];
        while (absent != 0 && count < destinations.size()) {
            const auto offset = static_cast<std::uint64_t>(std::countr_zero(absent));
            const auto id = first + word * kWordBits + offset;
            if (id > last) {
                break;
            }
            if (!reclamation_protected(root, roots, id)) {
                destinations[count++] = id;
            }
            absent &= absent - 1;
        }
    }
    return count;
}

} // namespace

bool reclamation_protected(PageRef root, const RootSet& roots, std::uint64_t id) noexcept {
    return id == root.id || id == roots.previous_root.id ||
           std::ranges::binary_search(std::span{roots.credits}.first(roots.credit_count), id);
}

ReclamationCensus::ReclamationCensus(std::uint64_t high_water) noexcept : high_water_(high_water) {}

Result<ReclamationCensus> ReclamationCensus::create(std::uint64_t high_water) try {
    if (high_water > kMaxMaintenancePageIds) {
        return page_error(ErrorCode::limit, "paged reclamation exceeds the physical census limit");
    }
    ReclamationCensus census(high_water);
    if (high_water <= kAddressesPerBitmapPage) {
        census.direct_.resize((high_water + kWordBits - 1) / kWordBits);
    } else {
        const auto band_pages = (high_water - 1) / (kBandCount * kAddressesPerBitmapPage) + 1;
        census.band_size_ = band_pages * kAddressesPerBitmapPage;
    }
    return census;
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot allocate paged reclamation census");
}

Result<void> ReclamationCensus::spill(Band& band, std::size_t index) {
    if (!staged_) {
        auto opened = StagedPageImages::create(kMaxCensusPages);
        if (!opened) {
            return std::unexpected(std::move(opened.error()));
        }
        staged_.emplace(std::move(*opened));
    }
    const auto frame = std::span{*band.pending};
    core::write_le(frame.first<sizeof(std::uint32_t)>(), band.tail);
    core::write_le(frame.subspan<kBandOffset, sizeof(std::uint32_t)>(), static_cast<std::uint32_t>(index));
    core::write_le(frame.last<sizeof(std::uint32_t)>(), frame_checksum(frame));
    if (auto written = staged_->append(*band.pending); !written) {
        return written;
    }
    band.tail = static_cast<std::uint32_t>(staged_->size());
    ++band.frames;
    band.used = 0;
    return {};
}

Result<void> ReclamationCensus::mark(std::uint64_t id) try {
    if (id == 0 || id > high_water_) {
        return page_error(ErrorCode::corruption, "paged census address escapes its extent");
    }
    if (recorded_ == kMaxMaintenancePageReads) {
        return page_error(ErrorCode::limit, "paged reclamation graph exceeds its read limit");
    }
    if (band_size_ == 0) {
        set_bit(direct_, id - 1);
    } else {
        const auto index = (id - 1) / band_size_;
        auto& band = bands_[index];
        if (!band.pending) {
            band.pending = std::make_unique_for_overwrite<PageImage>();
        }
        if (band.used == kMarksPerPage) {
            if (auto written = spill(band, index); !written) {
                return written;
            }
        }
        const auto offset = kRecordOffset + band.used * sizeof(std::uint32_t);
        core::write_le(std::span{*band.pending}.subspan(offset).first<sizeof(std::uint32_t)>(),
                       static_cast<std::uint32_t>(id));
        ++band.used;
    }
    ++recorded_;
    return {};
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot allocate paged reclamation census window");
}

Result<void> ReclamationCensus::load(std::size_t index, std::uint64_t first, std::uint64_t last,
                                     std::span<std::uint64_t> bitmap) const {
    const auto apply = [&](const PageImage& frame, std::size_t used) -> Result<void> {
        for (std::size_t record = 0; record < used; ++record) {
            const auto offset = kRecordOffset + record * sizeof(std::uint32_t);
            const auto id =
                core::read_le<std::uint32_t>(std::span{frame}.subspan(offset).first<sizeof(std::uint32_t)>());
            if (id < first || id > last) {
                return page_error(ErrorCode::corruption, "paged census address escapes its band");
            }
            set_bit(bitmap, id - first);
        }
        return {};
    };
    const auto& band = bands_[index];
    if (band.pending) {
        if (auto applied = apply(*band.pending, band.used); !applied) {
            return applied;
        }
    }
    auto link = band.tail;
    PageImage frame;
    for (std::size_t remaining = band.frames; remaining != 0; --remaining) {
        if (!staged_ || link == 0 || link > staged_->size()) {
            return page_error(ErrorCode::corruption, "invalid paged census frame link");
        }
        if (auto read = staged_->read(link - 1, frame); !read) {
            return read;
        }
        const auto bytes = std::span{frame};
        const auto previous = core::read_le<std::uint32_t>(bytes.first<sizeof(std::uint32_t)>());
        if (previous >= link ||
            core::read_le<std::uint32_t>(bytes.subspan<kBandOffset, sizeof(std::uint32_t)>()) != index ||
            core::read_le<std::uint32_t>(bytes.last<sizeof(std::uint32_t)>()) != frame_checksum(bytes)) {
            return page_error(ErrorCode::corruption, "invalid paged census frame");
        }
        if (auto applied = apply(frame, kMarksPerPage); !applied) {
            return applied;
        }
        link = previous;
    }
    if (link != 0) {
        return page_error(ErrorCode::corruption, "invalid paged census frame count");
    }
    return {};
}

Result<std::size_t> ReclamationCensus::select(PageRef root, const RootSet& roots,
                                              std::span<std::uint64_t> destinations) const try {
    if (destinations.size() > kRootCreditLimit || roots.credit_count > kRootCreditLimit) {
        return page_error(ErrorCode::limit, "paged census exceeds its candidate limit");
    }
    if (band_size_ == 0) {
        return collect(root, roots, 1, high_water_, direct_, destinations);
    }
    std::vector<std::uint64_t> bitmap;
    std::size_t count = 0;
    for (std::uint64_t first = 1; first <= high_water_ && count < destinations.size(); first += band_size_) {
        const auto last = std::min(first + band_size_ - 1, high_water_);
        bitmap.assign((last - first) / kWordBits + 1, 0);
        if (auto loaded = load((first - 1) / band_size_, first, last, bitmap); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        count += collect(root, roots, first, last, bitmap, destinations.subspan(count));
    }
    return count;
} catch (const std::bad_alloc&) {

    return page_error(ErrorCode::limit, "cannot allocate paged reclamation census bitmap");
}

/// Walk the gaps between occupied IDs, carrying the next eligible address across band boundaries.
Result<std::size_t> ReclamationCensus::visit_absent_runs(const VisitAbsent& visit) const try {
    if (!visit) {
        return page_error(ErrorCode::invalid_argument, "paged census needs a range visitor");
    }
    std::uint64_t start = 1;
    std::size_t submitted = 0;
    const auto reached = [&](std::uint64_t id) -> Result<void> {
        if (id > start) {
            if (auto emitted = visit(start, id - start); !emitted) {
                return emitted;
            }
            submitted += static_cast<std::size_t>(id - start);
        }
        start = id + 1;
        return {};
    };
    std::vector<std::uint64_t> scratch;
    const auto stride = band_size_ == 0 ? high_water_ : band_size_;
    for (std::uint64_t first = 1; first <= high_water_; first += stride) {
        auto bitmap = std::span<const std::uint64_t>{direct_};
        if (band_size_ != 0) {
            const auto last = std::min(first + stride - 1, high_water_);
            scratch.assign((last - first) / kWordBits + 1, 0);
            if (auto loaded = load((first - 1) / stride, first, last, scratch); !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
            bitmap = scratch;
        }
        for (std::size_t index = 0; index < bitmap.size(); ++index) {
            auto word = bitmap[index];
            while (word != 0) {
                const auto bit = static_cast<std::uint64_t>(std::countr_zero(word));
                if (auto emitted = reached(first + index * kWordBits + bit); !emitted) {
                    return std::unexpected(std::move(emitted.error()));
                }
                word &= word - 1;
            }
        }
    }
    if (auto emitted = reached(high_water_ + 1); !emitted) {
        return std::unexpected(std::move(emitted.error()));
    }
    return submitted;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::storage::paged
