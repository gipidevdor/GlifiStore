#pragma once

#include "glifistore/error.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <functional>
#include <memory>
#include <new>
#include <utility>

namespace glifistore::concurrency {
namespace detail {
struct ImmutablePublicationTestAccess;
}

/// Single-publisher immutable generations with bounded reader hazard protection.
/// Publish and publisher-only inspection require external serialization; prepare is independent.
/// Readers use no publisher mutex. Shared-pointer operations, allocation, payload destruction
/// and the complete snapshot operation are not promised to be lock-free by the C++ standard.
/// No operation may overlap destruction of this object; returned snapshots may outlive it.
template <typename T, std::size_t MaxReaders = 128, std::size_t MaxAttempts = 16> class ImmutablePublication {
    friend struct detail::ImmutablePublicationTestAccess;
    static_assert(MaxReaders > 0);
    static_assert(MaxAttempts > 0);

    struct Node {
        explicit Node(std::shared_ptr<const T> snapshot) : value(std::move(snapshot)) {}

        const std::shared_ptr<const T> value;
    };

    struct HazardSlot {
        std::atomic<bool> claimed{false};
        std::atomic<Node*> pointer{nullptr};
    };

    class HazardGuard {
      public:
        explicit HazardGuard(HazardSlot& slot) noexcept : slot_(slot) {}

        ~HazardGuard() {
            slot_.pointer.store(nullptr, std::memory_order_seq_cst);
            slot_.claimed.store(false, std::memory_order_seq_cst);
        }

        HazardGuard(const HazardGuard&) = delete;
        HazardGuard& operator=(const HazardGuard&) = delete;

      private:
        HazardSlot& slot_;
    };

  public:
    /// Owns all allocation needed to publish one generation after a durable boundary.
    class Prepared {
        friend class ImmutablePublication;

      public:
        Prepared(Prepared&&) noexcept = default;
        Prepared& operator=(Prepared&&) noexcept = default;
        Prepared(const Prepared&) = delete;
        Prepared& operator=(const Prepared&) = delete;

        [[nodiscard]] explicit operator bool() const noexcept {
            return static_cast<bool>(node_);
        }

      private:
        explicit Prepared(std::unique_ptr<Node> node) noexcept : node_(std::move(node)) {}

        std::unique_ptr<Node> node_;
    };

    ImmutablePublication() = default;
    ImmutablePublication(const ImmutablePublication&) = delete;
    ImmutablePublication& operator=(const ImmutablePublication&) = delete;
    ImmutablePublication(ImmutablePublication&&) = delete;
    ImmutablePublication& operator=(ImmutablePublication&&) = delete;

    /// Prepares all node allocation before publication. The supplied value must remain immutable.
    /// Allocation errors are mapped to limit; constructing the Error itself may still allocate.
    [[nodiscard]] static Result<Prepared> prepare(std::shared_ptr<const T> value) {
        if (!value) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "immutable publication requires a non-null value"});
        }
        try {
            return Prepared(std::make_unique<Node>(std::move(value)));
        } catch (const std::bad_alloc&) {
            return std::unexpected(Error{ErrorCode::limit, "immutable publication allocation failed"});
        }
    }

    /// Publish with no allocation. A nonempty Prepared and exclusive publisher ownership are required.
    /// Reclaiming an unpinned generation can run T's destructor; that work has no lock-free guarantee.
    void publish(Prepared&& prepared) noexcept {
        assert(prepared.node_);
        collect();
        Node* const next = prepared.node_.get();
        [[maybe_unused]] Node* const previous = published_.exchange(next, std::memory_order_seq_cst);
        assert(previous == current_.get());
        auto previous_owner = std::move(current_);
        current_ = std::move(prepared.node_);
        if (previous_owner) {
            // collect() retained at most one distinct node per hazard slot. This extra slot
            // accommodates the generation retired by the exchange without allocating.
            assert(retired_count_ < retired_.size());
            retired_[retired_count_++] = std::move(previous_owner);
        }
        collect();
    }

    /// Pins one immutable value, or reports closed/busy. Successful protection is bounded to
    /// MaxReaders claims and MaxAttempts validations; no wait or unbounded CAS loop occurs.
    [[nodiscard]] Result<std::shared_ptr<const T>> snapshot() const {
        HazardSlot* slot = nullptr;
        for (auto& candidate : hazards_) {
            bool expected = false;
            if (candidate.claimed.compare_exchange_strong(expected, true, std::memory_order_seq_cst,
                                                          std::memory_order_seq_cst)) {
                slot = &candidate;
                break;
            }
        }
        if (!slot) {
            return std::unexpected(Error{ErrorCode::busy, "immutable snapshot acquisition slots exhausted"});
        }
        const HazardGuard guard(*slot);
        for (std::size_t attempt = 0; attempt < MaxAttempts; ++attempt) {
            Node* const candidate = published_.load(std::memory_order_seq_cst);
            slot->pointer.store(candidate, std::memory_order_seq_cst);
            Node* const validated = published_.load(std::memory_order_seq_cst);
            if (candidate != validated) {
                continue;
            }
            if (!validated) {
                return std::unexpected(Error{ErrorCode::closed, "no immutable generation is published"});
            }
            // A retirement scan sees the matching hazard until the copy completes.
            // The validating load supplies the pointer to that allocation, including
            // when a later published node reused the first load's address.
            std::shared_ptr<const T> value = validated->value;
            return value;
        }
        return std::unexpected(Error{ErrorCode::busy, "immutable generation changed during acquisition"});
    }

    /// Borrowed publisher view, valid until the next publish; requires publisher serialization.
    [[nodiscard]] const std::shared_ptr<const T>& current_for_writer() const noexcept {
        return current_ ? current_->value : empty_;
    }

    /// Reports native publication/claim/hazard atomics only, not shared_ptr or payload progress.
    [[nodiscard]] bool metadata_is_lock_free() const noexcept {
        if (!published_.is_lock_free()) {
            return false;
        }
        for (const auto& slot : hazards_) {
            if (!slot.claimed.is_lock_free() || !slot.pointer.is_lock_free()) {
                return false;
            }
        }
        return true;
    }

    /// Diagnostic inspection for the serialized publisher. Does not include values pinned by shared_ptr.
    [[nodiscard]] std::size_t retired_count_for_writer() const noexcept {
        return retired_count_;
    }

    static constexpr std::size_t reader_capacity() noexcept {
        return MaxReaders;
    }

  private:
    void collect() noexcept {
        if (retired_count_ == 0) {
            return;
        }
        std::array<Node*, MaxReaders> protected_nodes;
        std::size_t protected_count = 0;
        for (const auto& slot : hazards_) {
            if (auto* const node = slot.pointer.load(std::memory_order_seq_cst)) {
                protected_nodes[protected_count++] = node;
            }
        }
        // Only the initialized prefix participates in membership checks.
        const auto begin = protected_nodes.data();
        const auto end = begin + protected_count;
        constexpr std::size_t kMinimumSortedMembership = 64;
        if (protected_count >= kMinimumSortedMembership && retired_count_ >= kMinimumSortedMembership) {
            const std::less<Node*> address_order;
            std::sort(begin, end, address_order);
            reclaim_unprotected(
                [=](Node* address) { return std::binary_search(begin, end, address, address_order); });
        } else {
            reclaim_unprotected([=](const Node* address) { return std::find(begin, end, address) != end; });
        }
    }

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
