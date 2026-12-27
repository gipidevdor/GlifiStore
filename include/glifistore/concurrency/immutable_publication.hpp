// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/** @file
 *  @brief Single-publisher immutable generations and bounded reader acquisition.
 *  @ingroup api_concurrency
 */

#pragma once

#include "glifistore/error.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <span>
#include <utility>

namespace glifistore::concurrency {
namespace detail {
struct ImmutablePublicationTestAccess;
}

/** @brief Publish immutable generations to readers that acquire shared ownership.
 *  @ingroup api_concurrency
 *  @tparam T Immutable payload type.
 *  @tparam MaxReaders Positive number of simultaneous acquisition slots.
 *  @tparam MaxAttempts Positive validation attempt limit per acquisition.
 *
 *  Serialize publish() and publisher-only inspection externally. Readers acquire without a
 *  publisher mutex and protect the node while copying its shared owner. Returned snapshots
 *  may outlive the publication object. End all in-progress calls before destroying it.
 */
template <typename T, std::size_t MaxReaders = 128, std::size_t MaxAttempts = 16> class ImmutablePublication {
    friend struct detail::ImmutablePublicationTestAccess;
    static_assert(MaxReaders > 0);
    static_assert(MaxReaders < std::numeric_limits<std::size_t>::max());
    static_assert(MaxAttempts > 0);

    struct Node {
        /// Own the immutable payload separately from its publication address.
        explicit Node(std::shared_ptr<const T> snapshot) noexcept : value(std::move(snapshot)) {}

        const std::shared_ptr<const T> value;
    };

    class HazardSlot {
      public:
        /// Acquire exclusive use of this slot for one snapshot handshake.
        [[nodiscard]] bool try_claim() noexcept {
            bool expected = false;
            return claimed_.compare_exchange_strong(expected, true, std::memory_order_seq_cst,
                                                    std::memory_order_seq_cst);
        }

        /// Publish the claimant's provisional address before validation.
        void protect(Node* candidate) noexcept {
            pointer_.store(candidate, std::memory_order_seq_cst);
        }

        /// Stop protecting the address before handing the slot to another claimant.
        void release() noexcept {
            protect(nullptr);
            claimed_.store(false, std::memory_order_seq_cst);
        }

        /// Read the address for membership only. The reader may still be validating it.
        [[nodiscard]] Node* observe() const noexcept {
            return pointer_.load(std::memory_order_seq_cst);
        }

        /// Report the capability of the slot's two metadata atomics.
        [[nodiscard]] bool is_lock_free() const noexcept {
            return claimed_.is_lock_free() && pointer_.is_lock_free();
        }

      private:
        std::atomic<bool> claimed_{false};
        std::atomic<Node*> pointer_{nullptr};
    };

    class HazardGuard {
      public:
        /// Associate scope exit with the reader's already claimed slot.
        explicit HazardGuard(HazardSlot& slot) noexcept : slot_(slot) {}

        /// Clear the published hazard before making its slot available again.
        ~HazardGuard() {
            slot_.release();
        }

        HazardGuard(const HazardGuard&) = delete;
        HazardGuard& operator=(const HazardGuard&) = delete;

      private:
        HazardSlot& slot_;
    };

  public:
    /** @brief Move-only owner of one fully allocated publication node.
     *  @ingroup api_concurrency
     *
     *  prepare() creates the node. publish() consumes it. A moved-from or consumed
     *  preparation is empty.
     */
    class Prepared {
        friend class ImmutablePublication;

      public:
        /// Transfer ownership of the prepared node and leave the source empty.
        Prepared(Prepared&&) noexcept = default;

        /// On assignment between distinct objects, replace the destination's node with the source's.
        /// The source is left empty.
        Prepared& operator=(Prepared&&) noexcept = default;
        Prepared(const Prepared&) = delete;
        Prepared& operator=(const Prepared&) = delete;

        /// Return true while this object owns a node ready to publish.
        [[nodiscard]] explicit operator bool() const noexcept {
            return static_cast<bool>(node_);
        }

      private:
        /// Accept the unique node produced by the preparation factory.
        explicit Prepared(std::unique_ptr<Node> node) noexcept : node_(std::move(node)) {}

        std::unique_ptr<Node> node_;
    };

    ImmutablePublication() = default;
    ImmutablePublication(const ImmutablePublication&) = delete;
    ImmutablePublication& operator=(const ImmutablePublication&) = delete;
    ImmutablePublication(ImmutablePublication&&) = delete;
    ImmutablePublication& operator=(ImmutablePublication&&) = delete;

    /** @brief Allocate one publication node independently of the publisher lock.
     *  @param value Non-null shared owner of the payload.
     *  @pre Keep the payload immutable while it is prepared, published or held by readers.
     *  @return A prepared generation, `ErrorCode::invalid_argument` for a null owner, or
     *  `ErrorCode::limit` with an empty diagnostic when allocating the node fails.
     *  Failure preserves its category if the diagnostic cannot allocate.
     */
    [[nodiscard]] static Result<Prepared> prepare(std::shared_ptr<const T> value) {
        if (!value) {
            return glifistore::detail::failure_with_optional_text(
                ErrorCode::invalid_argument, "immutable publication requires a non-null value");
        }
        try {
            return Prepared(std::make_unique<Node>(std::move(value)));
        } catch (const std::bad_alloc&) {
            return std::unexpected(Error{ErrorCode::limit, {}});
        }
    }

    /** @brief Consume the prepared generation and publish it to readers without allocating a node.
     *  @param prepared Nonempty preparation to consume.
     *  @pre Hold exclusive publisher authority.
     *  Reclamation may destroy a retired payload and run its destructor on the publisher thread.
     */
    void publish(Prepared&& prepared) noexcept {
        assert(prepared.node_);
        install(std::move(prepared.node_));
    }

    /// Withdraw this publication without allocation under exclusive publisher authority.
    /// Previously acquired strong owners remain valid. New snapshots can observe a closed publication.
    void clear_for_writer() noexcept {
        install({});
    }

    /** @brief Acquire an owning shared pointer to a validated immutable generation.
     *  @return The generation, `ErrorCode::closed` when there is no published value, or
     *  `ErrorCode::busy` if the acquisition slots or validation attempts are exhausted.
     *
     *  One acquisition examines at most MaxReaders slots and validates at most MaxAttempts
     *  times. The call releases its slot before returning. The returned shared owner preserves
     *  the payload independently of later publications. Failure preserves its category if the
     *  diagnostic cannot allocate.
     */
    [[nodiscard]] Result<std::shared_ptr<const T>> snapshot() const {
        HazardSlot* slot = nullptr;
        for (auto& candidate : hazards_) {
            if (candidate.try_claim()) {
                slot = &candidate;
                break;
            }
        }
        if (!slot) {
            return glifistore::detail::failure_with_optional_text(
                ErrorCode::busy, "immutable snapshot acquisition slots exhausted");
        }
        const HazardGuard guard(*slot);
        for (std::size_t attempt = 0; attempt < MaxAttempts; ++attempt) {
            Node* const candidate = published_.load(std::memory_order_seq_cst);
            slot->protect(candidate);
            Node* const validated = published_.load(std::memory_order_seq_cst);
            if (candidate != validated) {
                continue;
            }
            if (!validated) {
                return glifistore::detail::failure_with_optional_text(ErrorCode::closed,
                                                                      "no immutable generation is published");
            }
            // A retirement scan sees the matching hazard until the copy completes.
            // The validating load supplies the pointer to that allocation, including
            // when a later published node reused the first load's address.
            std::shared_ptr<const T> value = validated->value;
            return value;
        }
        return glifistore::detail::failure_with_optional_text(
            ErrorCode::busy, "immutable generation changed during acquisition");
    }

    /** @brief Borrow the publisher's current shared owner, which may be empty.
     *  @pre Hold exclusive publisher authority while borrowing.
     *  @return A reference valid until the next publish() or destruction, whichever comes first.
     */
    [[nodiscard]] const std::shared_ptr<const T>& current_for_writer() const& noexcept {
        return current_ ? current_->value : empty_;
    }

    /// Reject a borrow whose publication owner would expire with the call expression.
    const std::shared_ptr<const T>& current_for_writer() const&& = delete;

    /// Report the lock-free property of the publication, slot-claim and hazard-pointer atomics.
    [[nodiscard]] bool metadata_is_lock_free() const noexcept {
        if (!published_.is_lock_free()) {
            return false;
        }
        for (const auto& slot : hazards_) {
            if (!slot.is_lock_free()) {
                return false;
            }
        }
        return true;
    }

    /** @brief Count retired nodes kept by the publisher's reclamation state.
     *  @pre Hold exclusive publisher authority.
     *  The count tracks nodes in the publication object. Readers can hold independent shared owners.
     */
    [[nodiscard]] std::size_t retired_count_for_writer() const noexcept {
        return retired_count_;
    }

    /// Return the number of simultaneous acquisition slots.
    static constexpr std::size_t reader_capacity() noexcept {
        return MaxReaders;
    }

  private:
    /// Replace the published node, then reclaim only unprotected retired nodes.
    void install(std::unique_ptr<Node> next) noexcept {
        [[maybe_unused]] Node* const previous = published_.exchange(next.get(), std::memory_order_seq_cst);
        assert(previous == current_.get());
        auto previous_owner = std::move(current_);
        current_ = std::move(next);
        if (previous_owner) {
            // The previous boundary retained at most one node per hazard slot.
            // The spare slot holds this retirement until post-exchange collection.
            assert(retired_count_ < retired_.size());
            retired_[retired_count_++] = std::move(previous_owner);
        }
        collect();
    }

    /// Collect published hazard pointers and choose a membership check for the observed sizes.
    void collect() noexcept {
        if (retired_count_ == 0) {
            return;
        }
        std::array<Node*, MaxReaders> protected_nodes;
        std::size_t protected_count = 0;
        for (const auto& slot : hazards_) {
            if (auto* const node = slot.observe()) {
                protected_nodes[protected_count++] = node;
            }
        }
        // Only the initialized prefix participates in membership checks.
        const auto observed = std::span{protected_nodes}.first(protected_count);
        constexpr std::size_t kMinimumSortedMembership = 64;
        if (protected_count >= kMinimumSortedMembership && retired_count_ >= kMinimumSortedMembership) {
            const std::less<Node*> address_order;
            std::ranges::sort(observed, address_order);
            reclaim_unprotected([observed, address_order](Node* address) {
                return std::ranges::binary_search(observed, address, address_order);
            });
        } else {
            reclaim_unprotected([observed](const Node* address) {
                return std::ranges::find(observed, address) != observed.end();
            });
        }
    }

    /// Release unprotected nodes and compact the remaining owners in place.
    template <typename ContainsAddress> void reclaim_unprotected(ContainsAddress contains) noexcept {
        std::size_t retained = 0;
        for (std::size_t index = 0; index < retired_count_; ++index) {
            if (contains(retired_[index].get())) {
                if (retained != index) {
                    retired_[retained] = std::move(retired_[index]);
                }
                ++retained;
            } else {
                retired_[index].reset();
            }
        }
        retired_count_ = retained;
        assert(retired_count_ <= MaxReaders);
    }

    mutable std::array<HazardSlot, MaxReaders> hazards_{};
    std::atomic<Node*> published_{nullptr};
    std::unique_ptr<Node> current_;
    std::array<std::unique_ptr<Node>, MaxReaders + 1> retired_{};
    std::size_t retired_count_ = 0;
    const std::shared_ptr<const T> empty_;
};

} // namespace glifistore::concurrency
