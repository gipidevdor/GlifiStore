// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/epochs.hpp"

#include <algorithm>
#include <new>
#include <utility>

namespace glifistore::storage::paged {
namespace {

/// Match generation and extent and admit only the canonical empty root epoch.
bool matches_epoch(const Anchor& anchor, const RootSet& roots) noexcept {
    if (!valid_anchor(anchor) || roots.generation != anchor.generation ||
        roots.high_water != anchor.high_water || roots.credit_count > roots.credits.size()) {
        return false;
    }
    if (anchor.generation == 0) {
        return anchor.high_water == 0 && anchor.root.is_null() && roots.catalog.is_null() &&
               roots.reusable.is_null() && roots.retirement.is_null() && roots.credit_count == 0 &&
               roots.previous_root.is_null() && roots.previous_high_water == 0 &&
               roots.previous_mode == AnchorMode::mirrored;
    }
    return valid_ref(anchor, anchor.root) && anchor.root.birth == anchor.generation;
}

} // namespace

/// Store the admitted anchor and root set as one immutable epoch.
RootEpoch::RootEpoch(ConstructionToken, const Anchor& anchor, const RootSet& roots,
                     std::shared_ptr<const Scope> scope) noexcept
    : anchor_(anchor), roots_(roots), scope_(std::move(scope)) {}

/// Borrow the generation descriptor while the root epoch is retained.
const Anchor& RootEpoch::anchor() const noexcept {
    return anchor_;
}

/// Borrow the roots paired with this epoch's immutable anchor.
const RootSet& RootEpoch::roots() const noexcept {
    return roots_;
}

/// Reserve the registry's bounded metadata once before entry insertion.
EpochRegistry::EpochRegistry(ConstructionToken, Identity identity, std::size_t capacity)
    : identity_(identity), capacity_(capacity), scope_(std::make_shared<const RootEpoch::Scope>()) {
    entries_.reserve(capacity_);
}

/// Admit a nonzero owner identity and bounded registry capacity.
Result<std::unique_ptr<EpochRegistry>> EpochRegistry::create(Identity identity, std::size_t capacity) try {
    if (identity == Identity{} || capacity == 0 || capacity > kMaxRootEpochs) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                              "invalid paged epoch registry settings");
    }
    return std::make_unique<EpochRegistry>(ConstructionToken{}, identity, capacity);
} catch (const std::bad_alloc&) {

    return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                          "insufficient memory for paged epoch registry");
}

/// Discard expired weak entries and retain a distinct generation in sorted order.
Result<std::shared_ptr<const RootEpoch>> EpochRegistry::register_epoch(const Anchor& anchor,
                                                                       const RootSet& roots) try {
    if (anchor.identity != identity_ || !matches_epoch(anchor, roots)) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                              "invalid paged epoch descriptor");
    }
    std::erase_if(entries_, [](const Entry& entry) { return entry.owner.expired(); });
    const auto position = std::ranges::lower_bound(entries_, anchor.generation, {}, &Entry::generation);
    if (position != entries_.end() && position->generation == anchor.generation) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::conflict,
                                                              "paged root generation is already registered");
    }
    if (entries_.size() == capacity_) {
        return glifistore::detail::failure_with_optional_text(ErrorCode::busy,
                                                              "paged root epoch capacity exhausted");
    }
    auto epoch = std::make_shared<const RootEpoch>(RootEpoch::ConstructionToken{}, anchor, roots, scope_);
    entries_.insert(position, Entry{anchor.generation, epoch});
    return epoch;
} catch (const std::bad_alloc&) {

    return glifistore::detail::failure_with_optional_text(ErrorCode::limit,
                                                          "insufficient memory for paged root epoch");
}

bool EpochRegistry::owns(const RootEpoch& epoch) const noexcept {
    return scope_ == epoch.scope_;
}

bool EpochRegistry::owns_epoch_owner(const std::shared_ptr<const RootEpoch>& epoch) const noexcept {
    if (!epoch || !owns(*epoch)) {
        return false;
    }
    const auto generation = epoch->anchor().generation;
    const auto entry = std::ranges::lower_bound(entries_, generation, {}, &Entry::generation);
    return entry != entries_.end() && entry->generation == generation && !entry->owner.owner_before(epoch) &&
           !epoch.owner_before(entry->owner);
}

/// Promote the first live weak owner to observe the exact minimum generation.
std::optional<std::uint64_t> EpochRegistry::oldest_live_generation() const noexcept {
    for (const auto& entry : entries_) {
        // Earlier entries have expired and serialized registration prevents
        // resurrection. This promotion is the observation of the exact floor.
        if (const auto epoch = entry.owner.lock()) {
            return entry.generation;
        }
    }
    return std::nullopt;
}

} // namespace glifistore::storage::paged
