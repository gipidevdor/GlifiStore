// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/row_cursor.hpp"

#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <new>
#include <utility>

namespace glifistore::storage::paged {
namespace {

using glifistore::detail::failure_with_optional_text;

/// Keep content reads within the epoch and outside its reserved addresses.
[[nodiscard]] bool content_page(const RootEpoch& epoch, PageRef ref) noexcept {
    const auto& roots = epoch.roots();
    const auto credits = std::span{roots.credits}.first(roots.credit_count);
    return valid_content_ref(epoch.anchor(), ref) && !std::ranges::binary_search(credits, ref.id);
}

} // namespace

struct RowDirectoryCursor::Impl {
    enum class State { active, ended, rejected };

    struct Edge {
        PageRef ref;
        std::optional<std::uint8_t> height{};
        std::optional<std::uint64_t> lower{};
        std::optional<std::uint64_t> upper{};
    };

    struct Frame {
        PageImage image;
        PageRef ref;
        std::optional<RowDirectoryView> node;
        std::optional<std::uint64_t> upper;
        std::size_t next_slot = 0;
        PageRef checked_record{};
        bool checked_bounds = false;
    };

    Impl(std::shared_ptr<const RootEpoch> root_epoch, const TableDescriptor& descriptor,
         const Reader& read_page, const File* native, const PageAdmission& admission,
         RowCursorLimits admitted_limits)
        : epoch(std::move(root_epoch)), table(descriptor), reader(read_page), file(native), admit(admission),
          limits(admitted_limits), state(table.row_directory.is_null() ? State::ended : State::active) {}

    /// A page on the active path already has a checked directory role.
    [[nodiscard]] bool on_path(PageRef ref) const noexcept {
        return std::ranges::any_of(std::span(frames).first(depth),
                                   [ref](const auto& frame) { return frame->ref.id == ref.id; });
    }

    [[nodiscard]] Result<RowDirectoryView> read_directory(PageRef ref, PageImage& image) {
        if (file) {
            if (auto charged = admit(ref, image.size()); !charged) {
                return std::unexpected(std::move(charged.error()));
            }
            return file->read_snapshot_row_directory(*epoch, ref, table.table_id, image);
        }
        if (auto loaded = reader(ref, PageKind::row_directory, image); !loaded) {
            return std::unexpected(std::move(loaded.error()));
        }
        return RowDirectoryView::open(image, ref, epoch->anchor().identity, table.table_id);
    }

    /// Extend the path only after the referenced node matches its parent edge.
    [[nodiscard]] Result<void> descend(const Edge& edge) {
        if (!content_page(*epoch, edge.ref) || depth == frames.size() || on_path(edge.ref)) {
            return failure_with_optional_text(
                ErrorCode::corruption, "paged cursor directory reference escapes its checkpoint or path");
        }
        if (limits.max_page_reads == 0) {
            return failure_with_optional_text(ErrorCode::limit, "paged cursor page budget exhausted");
        }
        auto& allocation = frames[depth];
        if (!allocation) {
            allocation = std::make_unique<Frame>();
        }
        auto& frame = *allocation;
        --limits.max_page_reads;
        frame.node.reset();
        auto node = read_directory(edge.ref, frame.image);
        if (!node) {
            return std::unexpected(std::move(node.error()));
        }
        if ((edge.height && node->height() != *edge.height) ||
            (edge.lower && node->minimum() != *edge.lower) ||
            (edge.upper && node->maximum_fence() >= *edge.upper)) {
            return failure_with_optional_text(ErrorCode::corruption,
                                              "paged cursor directory edge does not match");
        }
        frame.ref = edge.ref;
        frame.node = *node;
        frame.upper = edge.upper;
        frame.next_slot = 0;
        frame.checked_record = {};
        frame.checked_bounds =
            node->covers_table_bounds(previous_row, table.row_id_high_water, table.revision);
        ++depth;
        return {};
    }

    /// Open the next child with an exact lower fence and the nearest upper fence.
    [[nodiscard]] Result<void> descend_child(Frame& frame) {
        const auto child = frame.node->child(frame.next_slot++);
        const auto sibling = frame.node->child(frame.next_slot);
        const auto upper = sibling ? std::optional{sibling->minimum} : frame.upper;
        return descend(
            {child->page, static_cast<std::uint8_t>(frame.node->height() - 1), child->minimum, upper});
    }

    /// Position the checked stack before the requested entry, retaining its successors.
    [[nodiscard]] Result<bool> seek_to(std::uint64_t row_id) {
        if (auto root = descend({table.row_directory}); !root) {
            return std::unexpected(std::move(root.error()));
        }
        while (true) {
            auto& frame = *frames[depth - 1];
            const auto slot = frame.node->seek_slot(row_id);
            if (!slot) {
                return false;
            }
            frame.next_slot = *slot;
            if (frame.node->height() == 0) {
                return true;
            }
            if (auto child = descend_child(frame); !child) {
                return std::unexpected(std::move(child.error()));
            }
        }
    }

    [[nodiscard]] Result<void> admit_record(Frame& frame, PageRef ref) const {
        // The content range, credits and directory path remain immutable inside this leaf.
        if (ref != frame.checked_record) {
            if (!content_page(*epoch, ref) || on_path(ref)) {
                return failure_with_optional_text(
                    ErrorCode::corruption, "paged cursor record reference escapes its checkpoint or path");
            }
            frame.checked_record = ref;
        }
        return {};
    }

    /// Charge each visited identity. Its locator still needs a checked payload read.
    [[nodiscard]] Result<std::optional<RowDirectoryEntry>> visit(Frame& frame) {
        if (limits.max_row_visits == 0) {
            return failure_with_optional_text(ErrorCode::limit, "paged cursor row budget exhausted");
        }
        --limits.max_row_visits;
        const auto entry = frame.node->entry(frame.next_slot++);
        if (!entry || (!frame.checked_bounds &&
                       (entry->row_id <= previous_row || entry->row_id > table.row_id_high_water ||
                        entry->version > table.revision))) {
            return failure_with_optional_text(ErrorCode::corruption,
                                              "paged cursor row escapes its table identity or revision");
        }
        previous_row = entry->row_id;
        if (std::holds_alternative<RowTombstone>(entry->location)) {
            return std::nullopt;
        }
        if (const auto* record = std::get_if<RowRecordLocation>(&entry->location)) {
            if (auto admitted = admit_record(frame, record->page); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
        } else if (table.segment_manifest.is_null()) {
            return failure_with_optional_text(ErrorCode::corruption,
                                              "paged cursor segment location has no manifest");
        }
        return entry;
    }

    /// Visit left-to-right leaves with a bounded stack and settle each live locator before advancing.
    [[nodiscard]] Result<void> traverse(const Visitor& accept, const RunVisitor& run) {
        if (depth == 0) {
            if (auto root = descend({table.row_directory}); !root) {
                return root;
            }
        }
        while (depth != 0) {
            auto& frame = *frames[depth - 1];
            if (frame.next_slot == frame.node->size()) {
                --depth;
                continue;
            }
            if (frame.node->height() != 0) {
                if (auto child = descend_child(frame); !child) {
                    return child;
                }
                continue;
            }
            // Keep tight visit budgets on the scalar route, including the first exhausted slot.
            const bool runs = run && file && table.segment_manifest.is_null() && frame.checked_bounds &&
                              limits.max_row_visits >= frame.node->size() - frame.next_slot;
            while (frame.next_slot != frame.node->size()) {
                if (runs) {
                    if (const auto records = frame.node->record_run(frame.next_slot)) {
                        if (auto admitted = admit_record(frame, records->first.page); !admitted) {
                            return admitted;
                        }
                        if (auto accepted = run(*records); !accepted) {
                            return accepted;
                        }
                        frame.next_slot += records->count;
                        limits.max_row_visits -= records->count;
                        previous_row = records->row_id + (records->count - 1);
                        continue;
                    }
                }
                auto entry = visit(frame);
                if (!entry) {
                    return std::unexpected(std::move(entry.error()));
                }
                if (*entry) {
                    if (auto accepted = accept(**entry); !accepted) {
                        return accepted;
                    }
                }
            }
            --depth;
        }
        return {};
    }

    [[nodiscard]] Result<std::optional<RowDirectoryEntry>> advance() {
        if (depth == 0) {
            if (auto root = descend({table.row_directory}); !root) {
                return std::unexpected(std::move(root.error()));
            }
        }
        while (depth != 0) {
            auto& frame = *frames[depth - 1];
            if (frame.next_slot == frame.node->size()) {
                --depth;
                continue;
            }
            if (frame.node->height() != 0) {
                if (auto child = descend_child(frame); !child) {
                    return std::unexpected(std::move(child.error()));
                }
                continue;
            }
            auto entry = visit(frame);
            if (!entry || *entry) {
                return entry;
            }
        }
        return std::nullopt;
    }

    /// Drop traversal memory at a terminal result while retaining checkpoint authority.
    void finish(State terminal) noexcept {
        frames = {};
        depth = 0;
        state = terminal;
    }

    std::shared_ptr<const RootEpoch> epoch;
    TableDescriptor table;
    Reader reader;
    const File* file;
    PageAdmission admit;
    RowCursorLimits limits;
    State state;
    std::array<std::unique_ptr<Frame>, kMaxRowDirectoryHeight + 1> frames;
    std::size_t depth = 0;
    std::uint64_t previous_row = 0;
};

RowDirectoryCursor::RowDirectoryCursor(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

RowDirectoryCursor::RowDirectoryCursor(RowDirectoryCursor&&) noexcept = default;
RowDirectoryCursor& RowDirectoryCursor::operator=(RowDirectoryCursor&&) noexcept = default;
RowDirectoryCursor::~RowDirectoryCursor() = default;

/// Validate the admitted descriptor before creating any traversal state.
Result<RowDirectoryCursor> RowDirectoryCursor::open(std::shared_ptr<const RootEpoch> epoch,
                                                    const TableDescriptor& table, const Reader& reader,
                                                    RowCursorLimits limits) {
    return open_impl(std::move(epoch), table, reader, nullptr, {}, limits);
}

Result<RowDirectoryCursor> RowDirectoryCursor::open_native(std::shared_ptr<const RootEpoch> epoch,
                                                           const TableDescriptor& table, const File& file,
                                                           const PageAdmission& admission,
                                                           RowCursorLimits limits) {
    return open_impl(std::move(epoch), table, {}, &file, admission, limits);
}

Result<RowDirectoryCursor> RowDirectoryCursor::open_impl(std::shared_ptr<const RootEpoch> epoch,
                                                         const TableDescriptor& table, const Reader& reader,
                                                         const File* file, const PageAdmission& admission,
                                                         RowCursorLimits limits) try {
    if (!epoch || (file ? !admission : !reader) || !valid_anchor(epoch->anchor()) || table.table_id == 0 ||
        table.schema_version == 0 || table.revision == 0 || table.revision > epoch->anchor().generation ||
        (!table.row_directory.is_null() &&
         (table.row_id_high_water == 0 || !content_page(*epoch, table.row_directory))) ||
        (!table.segment_manifest.is_null() && !content_page(*epoch, table.segment_manifest))) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "invalid paged row cursor binding");
    }
    return RowDirectoryCursor{
        std::make_unique<Impl>(std::move(epoch), table, reader, file, admission, limits)};
} catch (const std::bad_alloc&) {

    return failure_with_optional_text(ErrorCode::limit, "cannot allocate paged row cursor");
}

Result<bool> RowDirectoryCursor::seek_exact(std::uint64_t row_id) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return failure_with_optional_text(ErrorCode::closed, "paged row cursor is closed");
    }
    if (row_id == 0 || impl_->depth != 0 || impl_->previous_row != 0) {
        return failure_with_optional_text(ErrorCode::invalid_argument,
                                          "paged row cursor seek needs a fresh identity");
    }
    if (impl_->state == Impl::State::ended) {
        return false;
    }
    auto positioned = impl_->seek_to(row_id);
    if (!positioned) {
        impl_->finish(Impl::State::rejected);
    } else if (!*positioned) {
        impl_->finish(Impl::State::ended);
    }
    return positioned;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return failure_with_optional_text(ErrorCode::limit, "cannot allocate paged row cursor frame");
}

/// Expose only complete locators and close on the first failure.
Result<std::optional<RowDirectoryEntry>> RowDirectoryCursor::next() try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return failure_with_optional_text(ErrorCode::closed, "paged row cursor is closed");
    }
    if (impl_->state == Impl::State::ended) {
        return std::nullopt;
    }
    auto result = impl_->advance();
    if (!result) {
        impl_->finish(Impl::State::rejected);
    } else if (!*result) {
        impl_->finish(Impl::State::ended);
    }
    return result;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return failure_with_optional_text(ErrorCode::limit, "cannot allocate paged row cursor frame");
}

Result<void> RowDirectoryCursor::visit_all(const Visitor& visitor, const RunVisitor& run) try {
    if (!impl_ || impl_->state == Impl::State::rejected) {
        return failure_with_optional_text(ErrorCode::closed, "paged row cursor is closed");
    }
    if (!visitor) {
        return failure_with_optional_text(ErrorCode::invalid_argument, "missing paged row cursor visitor");
    }
    if (impl_->state == Impl::State::ended) {
        return {};
    }
    auto result = impl_->traverse(visitor, run);
    impl_->finish(result ? Impl::State::ended : Impl::State::rejected);
    return result;
} catch (const std::bad_alloc&) {

    impl_->finish(Impl::State::rejected);
    return failure_with_optional_text(ErrorCode::limit, "cannot allocate paged row cursor frame");
}

} // namespace glifistore::storage::paged
