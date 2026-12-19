// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/paged_table.hpp"

#include "core/state.hpp"
#include "execution/paged_row_spool.hpp"

#include <cassert>
#include <optional>
#include <utility>

namespace glifistore::detail {
namespace {

// The old table, incoming fixed-width cells and the statement TEXT allowance
// can coexist while constraint checks precede the final catalog byte limit.
constexpr std::uint64_t kTableSpoolBytes =
    2 * kMaxCatalogBytes + kMaxStatementTextBytes +
    kMaxRows * (PagedRowSpool::kRecordOverhead + PagedRowSpool::kIdentityBytes);

[[nodiscard]] std::unexpected<Error> invalid_table_frame() noexcept {
    return failure_with_optional_text(ErrorCode::corruption, "private table row differs from its extent");
}

} // namespace

struct PagedTableBuffer::State {
    explicit State(std::size_t columns) noexcept : width(columns) {}

    const std::size_t width;
    std::uint64_t last = 0;
    PagedRowOffsets offsets{kMaxRows, kTableSpoolBytes};
    std::optional<PagedRowSpool> spool;
    bool rejected = false;
};

PagedTableBuffer::PagedTableBuffer(std::size_t width) : state_(std::make_unique<State>(width)) {}

PagedTableBuffer::~PagedTableBuffer() = default;

PagedTableBuffer::Checkpoint::Checkpoint(const PagedTableBuffer& owner, std::uint64_t extent,
                                         std::uint64_t last, bool rejected,
                                         PagedRowOffsets::Checkpoint&& offsets) noexcept
    : owner_(&owner), extent_(extent), last_(last), rejected_(rejected), offsets_(std::move(offsets)) {}

PagedTableBuffer::Checkpoint::Checkpoint(Checkpoint&& other) noexcept
    : owner_(std::exchange(other.owner_, nullptr)), extent_(other.extent_), last_(other.last_),
      rejected_(other.rejected_), offsets_(std::move(other.offsets_)) {}

PagedTableBuffer::Checkpoint PagedTableBuffer::checkpoint() const noexcept {
    return Checkpoint(*this, state_->spool ? state_->spool->extent() : 0, state_->last, state_->rejected,
                      state_->offsets.checkpoint());
}

void PagedTableBuffer::restore(Checkpoint&& saved) noexcept {
    assert(saved.owner_ == this);
    if (state_->spool) {
        state_->spool->restore_extent(saved.extent_);
    }
    state_->offsets.restore(std::move(saved.offsets_));
    state_->last = saved.last_;
    state_->rejected = saved.rejected_;
    saved.owner_ = nullptr;
}

Result<void> PagedTableBuffer::admit_append(std::uint64_t id, std::size_t width) {
    if (state_->rejected || width != state_->width || id <= state_->last) {
        return invalid_table_frame();
    }
    if (state_->offsets.size() == kMaxRows) {
        return failure_with_optional_text(ErrorCode::limit, "table exceeds row limit");
    }
    if (!state_->spool) {
        auto opened = PagedRowSpool::open(kTableSpoolBytes, PagedRowSpool::IdentityMode::row_id);
        if (!opened) {
            return std::unexpected(std::move(opened.error()));
        }
        state_->spool.emplace(std::move(*opened));
    }
    return {};
}

Result<void> PagedTableBuffer::retain_append(std::uint64_t id, Result<std::uint64_t> offset) {
    if (!offset) {
        return std::unexpected(std::move(offset.error()));
    }
    if (auto retained = state_->offsets.append(*offset); !retained) {
        state_->rejected = true;
        return retained;
    }
    state_->last = id;
    return {};
}

Result<void> PagedTableBuffer::append(std::uint64_t id, const Row& values) {
    if (auto admitted = admit_append(id, values.values.size()); !admitted) {
        return admitted;
    }
    return retain_append(id, state_->spool->append(values, id));
}

Result<void> PagedTableBuffer::append_bigints(std::uint64_t id, std::span<const std::int64_t> values) {
    if (auto admitted = admit_append(id, values.size()); !admitted) {
        return admitted;
    }
    return retain_append(id, state_->spool->append_bigints(values, id));
}

Result<void> PagedTableBuffer::append_bigints(std::uint64_t id,
                                              storage::paged::CheckedInlineBigintStream values) {
    if (auto admitted = admit_append(id, values.size()); !admitted) {
        return admitted;
    }
    return retain_append(id, state_->spool->append_bigints(values, id));
}

Result<PagedWriteRow> PagedTableBuffer::read(std::size_t ordinal) const {
    const auto offset = state_->offsets.at(ordinal);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    std::uint64_t id = 0;
    auto values = state_->spool->read(*offset, nullptr, &id);
    if (!values) {
        return std::unexpected(std::move(values.error()));
    }
    if (id == 0 || id > state_->last || values->values.size() != state_->width) {
        return invalid_table_frame();
    }
    return PagedWriteRow{id, std::move(*values)};
}

Result<PagedPrivateRow> PagedTableBuffer::read_bigint_stream(std::size_t ordinal) const {
    const auto offset = state_->offsets.at(ordinal);
    if (!offset) {
        return std::unexpected(offset.error());
    }
    auto row = state_->spool->read_bigint_stream(*offset, state_->width);
    if (!row) {
        return row;
    }
    if (row->id == 0 || row->id > state_->last || row->width() != state_->width) {
        return invalid_table_frame();
    }
    return row;
}

std::size_t PagedTableBuffer::size() const noexcept {
    return state_->offsets.size();
}

std::size_t PagedTableBuffer::column_count() const noexcept {
    return state_->width;
}

std::uint64_t PagedTableBuffer::last_row_id() const noexcept {
    return state_->last;
}

} // namespace glifistore::detail
