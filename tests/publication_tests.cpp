// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/concurrency/immutable_publication.hpp"

#include <array>
#include <atomic>
#include <barrier>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>

namespace glifistore::concurrency::detail {

// This test-only friend exercises hazardous pauses without callbacks or conditional
// production definitions. Real readers execute the same claim/store/validate order.
struct ImmutablePublicationTestAccess {
    template <typename T, std::size_t Readers, std::size_t Attempts> class Guard {
      public:
        /// Owns the reader slot until the guard transfers or releases it.
        Guard(ImmutablePublication<T, Readers, Attempts>& owner, std::size_t index) noexcept
            : owner_(&owner), index_(index) {}

        /// Owns the reader slot until the guard transfers or releases it.
        Guard(Guard&& other) noexcept : owner_(std::exchange(other.owner_, nullptr)), index_(other.index_) {}

        /// Releases this guard before transferring the other reader slot.
        Guard& operator=(Guard&& other) noexcept {
            if (this != &other) {
                release();
                owner_ = std::exchange(other.owner_, nullptr);
                index_ = other.index_;
            }
            return *this;
        }

        /// Releases the reader slot at the end of the guard’s lifetime.
        ~Guard() {
            release();
        }

        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;

        /// Reads the object protected by the guard’s current hazard slot.
        const T& value() const {
            return ImmutablePublicationTestAccess::protected_value(*owner_, index_);
        }

        /// Clears the reader’s hazard and releases its claimed slot.
        void release() noexcept {
            if (owner_) {
                ImmutablePublicationTestAccess::release(*owner_, index_);
                owner_ = nullptr;
            }
        }

      private:
        ImmutablePublication<T, Readers, Attempts>* owner_;
        std::size_t index_;
    };

    /// Claims the specified reader slot for a deterministic hazard schedule.
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static Guard<T, Readers, Attempts> claim(ImmutablePublication<T, Readers, Attempts>& owner,
                                             std::size_t index) {
        if (index >= Readers) {
            throw std::runtime_error("invalid test hazard index");
        }
        auto& slot = owner.hazards_[index];
        bool expected = false;
        if (!slot.claimed.compare_exchange_strong(expected, true, std::memory_order_seq_cst,
                                                  std::memory_order_seq_cst)) {
            throw std::runtime_error("test hazard already occupied");
        }
        return Guard<T, Readers, Attempts>(owner, index);
    }

    /// Loads the currently published candidate at the selected memory order.
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static auto load_candidate(ImmutablePublication<T, Readers, Attempts>& owner) noexcept {
        return owner.published_.load(std::memory_order_seq_cst);
    }

    /// Publishes the candidate through this reader’s hazard slot.
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static void store_candidate(ImmutablePublication<T, Readers, Attempts>& owner, std::size_t index,
                                void* candidate) noexcept {
        owner.hazards_[index].pointer.store(
            static_cast<typename ImmutablePublication<T, Readers, Attempts>::Node*>(candidate),
            std::memory_order_seq_cst);
    }

    /// Rechecks the current publication after installing the hazard pointer.
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static auto validate_candidate(ImmutablePublication<T, Readers, Attempts>& owner,
                                   const void* candidate) noexcept {
        auto* const current = load_candidate(owner);
        return candidate == current ? current : nullptr;
    }

    /// Loops until the claimed slot protects a still-current candidate.
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static Guard<T, Readers, Attempts> protect(ImmutablePublication<T, Readers, Attempts>& owner,
                                               std::size_t index) {
        auto guard = claim(owner, index);
        auto* const current = load_candidate(owner);
        store_candidate(owner, index, current);
        if (!validate_candidate(owner, current)) {
            throw std::runtime_error("test hazard could not validate its generation");
        }
        return guard;
    }

  private:
    /// Clears the reader’s hazard and releases its claimed slot.
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static void release(ImmutablePublication<T, Readers, Attempts>& owner, std::size_t index) noexcept {
        owner.hazards_[index].pointer.store(nullptr, std::memory_order_seq_cst);
        owner.hazards_[index].claimed.store(false, std::memory_order_seq_cst);
    }

    /// Loads the protected publication from the selected hazard slot.
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static const T& protected_value(ImmutablePublication<T, Readers, Attempts>& owner, std::size_t index) {
        return *owner.hazards_[index].pointer.load(std::memory_order_seq_cst)->value;
    }
};

} // namespace glifistore::concurrency::detail

namespace {

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct Generation {
    inline static std::atomic<std::int64_t> live{0};
    const std::uint64_t sequence;
    const std::array<std::uint64_t, 4> check;

    /// Initializes the sentinel values and counts the live generation.
    explicit Generation(std::uint64_t value) : sequence(value), check{value, value, value, value} {
        live.fetch_add(1, std::memory_order_relaxed);
    }

    /// Updates the live-generation count on destruction.
    ~Generation() {
        live.fetch_sub(1, std::memory_order_relaxed);
    }

    Generation(const Generation&) = delete;
    Generation& operator=(const Generation&) = delete;
};

using Publication = glifistore::concurrency::ImmutablePublication<Generation>;
static_assert(!std::is_copy_constructible_v<Publication>);
static_assert(!std::is_move_constructible_v<Publication>);
static_assert(!std::is_copy_constructible_v<Publication::Prepared>);
static_assert(std::is_nothrow_move_constructible_v<Publication::Prepared>);
static_assert(noexcept(std::declval<Publication&>().publish(std::declval<Publication::Prepared&&>())));

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Checks every sentinel against the same published generation.
bool coherent(const Generation& value) {
    for (const auto element : value.check) {
        if (element != value.sequence) {
            return false;
        }
    }
    return true;
}

class StepGate {
  public:
    /// Advances the test sequence by compare-and-exchange and wakes waiting participants.
    bool advance(unsigned before, unsigned next) noexcept {
        const bool advanced =
            step_.compare_exchange_strong(before, next, std::memory_order_acq_rel, std::memory_order_acquire);
        if (!advanced) {
            cancel();
            return false;
        }
        step_.notify_all();
        return true;
    }

    /// Waits for the requested sequence value or cancellation.
    bool wait_for(unsigned target) const noexcept {
        auto current = step_.load(std::memory_order_acquire);
        while (current < target) {
            step_.wait(current, std::memory_order_acquire);
            current = step_.load(std::memory_order_acquire);
        }
        return current != kCancelled;
    }

    /// Publishes cancellation and notifies the waiting participants.
    void cancel() noexcept {
        step_.store(kCancelled, std::memory_order_release);
        step_.notify_all();
    }

  private:
    static constexpr auto kCancelled = std::numeric_limits<unsigned>::max();
    std::atomic<unsigned> step_{0};
};

struct ReleaseGate {
    StepGate& gate;

    /// Cancels the synchronization gate during test cleanup.
    ~ReleaseGate() {
        gate.cancel();
    }
};

enum class ReaderPause { before_hazard, before_validation, before_copy };

/// Pauses acquisition at three boundaries and admits only the already validated old owner.
void controlled_acquisition(ReaderPause pause) {
    using SmallPublication = glifistore::concurrency::ImmutablePublication<Generation, 1>;
    using Access = glifistore::concurrency::detail::ImmutablePublicationTestAccess;
    SmallPublication publication;
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(0))));
    std::weak_ptr<const Generation> old_value = publication.current_for_writer();
    StepGate gate;
    std::atomic<bool> failed{false};
    std::atomic<bool> validated{false};
    std::shared_ptr<const Generation> copied;
    std::jthread reader([&] {
        try {
            auto slot = Access::claim(publication, 0);
            auto* const candidate = Access::load_candidate(publication);
            if (pause != ReaderPause::before_hazard) {
                Access::store_candidate(publication, 0, candidate);
            }
            auto* target = pause == ReaderPause::before_copy
                               ? Access::validate_candidate(publication, candidate)
                               : nullptr;
            if (pause == ReaderPause::before_copy && !target) {
                failed.store(true, std::memory_order_relaxed);
                gate.cancel();
                return;
            }
            if (!gate.advance(0, 1) || !gate.wait_for(2)) {
                return;
            }
            if (pause == ReaderPause::before_hazard) {
                // Only store/compare the old address; never dereference an unvalidated candidate.
                Access::store_candidate(publication, 0, candidate);
            }
            if (pause != ReaderPause::before_copy) {
                target = Access::validate_candidate(publication, candidate);
            }
            validated.store(target != nullptr, std::memory_order_relaxed);
            if (target) {
                copied = target->value;
            }
            if (!gate.advance(2, 3) || !gate.wait_for(4)) {
                return;
            }
            slot.release();
            gate.advance(4, 5);
        } catch (...) {
            failed.store(true, std::memory_order_relaxed);
            gate.cancel();
        }
    });
    // Declared after the thread, so assertion failure releases it before jthread joins.
    const ReleaseGate release{gate};
    require(gate.wait_for(1), "reader reached the selected acquisition boundary");
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(1))));
    require(publication.retired_count_for_writer() == (pause == ReaderPause::before_hazard ? 0 : 1),
            "only a published hazard retains the replaced node");
    require(old_value.expired() == (pause == ReaderPause::before_hazard),
            "unprotected value expires while a protected value survives the writer");
    require(gate.advance(1, 2) && gate.wait_for(3), "reader validated or copied its selected candidate");
    require(!failed.load() && validated.load() == (pause == ReaderPause::before_copy),
            "a replaced candidate is rejected unless validation already linearized the snapshot");
    if (pause == ReaderPause::before_copy) {
        require(copied && copied->sequence == 0 && coherent(*copied),
                "validated acquisition copies the old immutable owner after replacement");
    } else {
        require(!copied, "rejected stale candidate is never dereferenced or copied");
    }
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(2))));
    require(gate.advance(3, 4) && gate.wait_for(5), "reader released its protected slot");
    reader.join();
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(3))));
    require(publication.retired_count_for_writer() == 0, "released hazard permits node reclamation");
    const auto current = take(publication.snapshot());
    require(current->sequence == 3 && coherent(*current), "public acquisition reuses the released slot");
    if (copied) {
        require(!old_value.expired() && copied->sequence == 0,
                "copied value survives node reclamation independently of its hazard");
        copied.reset();
    }
    require(old_value.expired(), "the final owning snapshot release reclaims the old value");
}

/// Checks clearing a claimed/null slot restores public acquisition admission.
void claimed_null_slot_admission_and_reuse() {
    using SmallPublication = glifistore::concurrency::ImmutablePublication<Generation, 2>;
    using Access = glifistore::concurrency::detail::ImmutablePublicationTestAccess;
    SmallPublication publication;
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(20))));
    std::weak_ptr<const Generation> retained = publication.current_for_writer();
    auto pending = Access::claim(publication, 0);
    auto protected_slot = Access::protect(publication, 1);
    const auto exhausted = publication.snapshot();
    require(!exhausted && exhausted.error().code == glifistore::ErrorCode::busy,
            "a claimed slot consumes capacity even before it contains a hazard");
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(21))));
    require(publication.retired_count_for_writer() == 1 && !retained.expired(),
            "claimed/null slot does not create a fictitious retired-node protection");
    pending.release();
    require(take(publication.snapshot())->sequence == 21,
            "clearing a claimed/null slot restores public acquisition admission");
    protected_slot.release();
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(22))));
    require(retained.expired() && publication.retired_count_for_writer() == 0,
            "released protected slot permits its own value to expire");
    auto reused = Access::protect(publication, 1);
    require(reused.value().sequence == 22, "the same hazard slot can protect a later generation");
}

/// Checks prepared ownership transfer, bounded retirement and snapshots surviving publisher destruction.
void ownership_and_terminal_lifetime() {
    require(Generation::live.load() == 0, "generation lifetime starts empty");
    std::shared_ptr<const Generation> retained;
    {
        Publication publication;
        require(publication.metadata_is_lock_free(),
                "native publication metadata is lock-free in this campaign");
        const auto empty = publication.snapshot();
        require(!empty && empty.error().code == glifistore::ErrorCode::closed,
                "uninitialized publication is closed");
        require(!publication.current_for_writer(), "uninitialized publisher has no current value");
        const auto rejected_null = Publication::prepare({});
        require(!rejected_null && rejected_null.error().code == glifistore::ErrorCode::invalid_argument,
                "null preparation cannot become a published generation");
        {
            auto discarded = Publication::prepare(std::make_shared<const Generation>(99));
            require(static_cast<bool>(discarded), "prepared token owns its generation");
            require(Generation::live.load() == 1, "prepared token retains allocated value");
        }
        require(Generation::live.load() == 0, "discarded unpublished value is released");
        auto prepared = take(Publication::prepare(std::make_shared<const Generation>(0)));
        auto moved = std::move(prepared);
        require(!prepared && static_cast<bool>(moved), "preparation transfers unique node ownership");
        publication.publish(std::move(moved));
        require(!moved && publication.current_for_writer()->sequence == 0,
                "publish consumes prepared ownership");
        retained = take(publication.snapshot());
        for (std::uint64_t sequence = 1; sequence <= 1000; ++sequence) {
            publication.publish(take(Publication::prepare(std::make_shared<const Generation>(sequence))));
            const auto current = take(publication.snapshot());
            require(current->sequence == sequence && coherent(*current),
                    "published immutable generation is complete");
            require(retained->sequence == 0 && coherent(*retained),
                    "older snapshot remains immutable and alive");
            require(publication.retired_count_for_writer() <= Publication::reader_capacity(),
                    "retired nodes stay bounded");
        }
        require(Generation::live.load() == 2, "only current and explicitly retained values remain");
    }
    require(retained->sequence == 0 && Generation::live.load() == 1,
            "snapshot survives publisher destruction");
    retained.reset();
    require(Generation::live.load() == 0, "last snapshot release destroys the value");
}

/// Checks that barrier-controlled readers retain old and acquire new generations.
void barrier_controlled_readers() {
    constexpr std::size_t kReaders = 8;
    Publication publication;
    publication.publish(take(Publication::prepare(std::make_shared<const Generation>(10))));
    std::barrier pinned(static_cast<std::ptrdiff_t>(kReaders + 1));
    std::barrier replaced(static_cast<std::ptrdiff_t>(kReaders + 1));
    std::atomic<bool> failed{false};
    std::array<std::jthread, kReaders> readers;
    for (auto& reader : readers) {
        reader = std::jthread([&] {
            const auto original = publication.snapshot();
            if (!original || (*original)->sequence != 10) {
                failed.store(true, std::memory_order_relaxed);
            }
            pinned.arrive_and_wait();
            replaced.arrive_and_wait();
            if (!original || (*original)->sequence != 10 || !coherent(**original)) {
                failed.store(true, std::memory_order_relaxed);
            }
            const auto next = publication.snapshot();
            if (!next || (*next)->sequence != 11 || !coherent(**next)) {
                failed.store(true, std::memory_order_relaxed);
            }
        });
    }
    pinned.arrive_and_wait();
    publication.publish(take(Publication::prepare(std::make_shared<const Generation>(11))));
    replaced.arrive_and_wait();
    for (auto& reader : readers) {
        reader.join();
    }
    require(!failed.load(), "barrier-controlled readers retain old and acquire new generations");
}

/// Checks that two distinct paused hazards retain two retired nodes.
void paused_hazards_and_bounded_retirement() {
    using SmallPublication = glifistore::concurrency::ImmutablePublication<Generation, 2>;
    using Access = glifistore::concurrency::detail::ImmutablePublicationTestAccess;
    SmallPublication publication;
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(0))));
    std::weak_ptr<const Generation> first_value = publication.current_for_writer();
    auto first_hazard = Access::protect(publication, 0);
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(1))));
    std::weak_ptr<const Generation> second_value = publication.current_for_writer();
    auto second_hazard = Access::protect(publication, 1);
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(2))));
    require(publication.retired_count_for_writer() == 2,
            "two distinct paused hazards retain two retired nodes");
    const auto saturated = publication.snapshot();
    require(!saturated && saturated.error().code == glifistore::ErrorCode::busy,
            "fully claimed hazard slots reject admission without waiting");
    for (std::uint64_t sequence = 3; sequence <= 100; ++sequence) {
        publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(sequence))));
        require(publication.retired_count_for_writer() == 2,
                "paused readers cannot cause an unbounded retired-node list");
        require(first_hazard.value().sequence == 0 && second_hazard.value().sequence == 1,
                "paused hazards protect the original immutable payloads");
    }
    require(!first_value.expired() && !second_value.expired(), "hazard-held values remain alive");
    first_hazard.release();
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(101))));
    require(first_value.expired() && !second_value.expired() && publication.retired_count_for_writer() == 1,
            "selective hazard release permits only the corresponding retired value to be reclaimed");
    const auto admitted = take(publication.snapshot());
    require(admitted->sequence == 101, "releasing one slot restores ordinary snapshot admission");
    second_hazard.release();
    publication.publish(take(SmallPublication::prepare(std::make_shared<const Generation>(102))));
    require(second_value.expired() && publication.retired_count_for_writer() == 0,
            "all retired nodes are reclaimed after their hazards leave");
}

/// Checks membership reclaims only the unprotected node and honors duplicate hazards.
void dense_hazard_membership_and_selective_reclamation() {
    using Access = glifistore::concurrency::detail::ImmutablePublicationTestAccess;
    constexpr std::size_t kRetired = 65;
    constexpr std::size_t kReleased = 7;
    Publication publication;
    using Guard = decltype(Access::protect(publication, 0));
    std::array<std::optional<Guard>, kRetired> guards;
    std::array<std::weak_ptr<const Generation>, kRetired> values;
    publication.publish(take(Publication::prepare(std::make_shared<const Generation>(0))));
    auto duplicate = Access::protect(publication, kRetired);
    for (std::size_t index = 0; index < kRetired; ++index) {
        guards[index].emplace(Access::protect(publication, index));
        values[index] = publication.current_for_writer();
        publication.publish(take(Publication::prepare(std::make_shared<const Generation>(index + 1))));
    }
    require(publication.retired_count_for_writer() == kRetired, "dense retirement keeps all protected nodes");

    guards.front().reset();
    guards[kReleased].reset();
    publication.publish(take(Publication::prepare(std::make_shared<const Generation>(kRetired + 1))));
    for (std::size_t index = 0; index < kRetired; ++index) {
        require(values[index].expired() == (index == kReleased),
                "membership reclaims only the unprotected node and honors duplicate hazards");
    }
    require(publication.retired_count_for_writer() == kRetired - 1,
            "selective reclamation compacts the owners");

    duplicate.release();
    publication.publish(take(Publication::prepare(std::make_shared<const Generation>(kRetired + 2))));
    require(values.front().expired() && publication.retired_count_for_writer() == kRetired - 2,
            "releasing the last duplicate permits reclamation across the membership crossover");
    for (auto& guard : guards) {
        guard.reset();
    }
    publication.publish(take(Publication::prepare(std::make_shared<const Generation>(kRetired + 3))));
    require(publication.retired_count_for_writer() == 0, "all dense retirement owners can be reclaimed");
    for (const auto& value : values) {
        require(value.expired(), "released hazard does not keep its generation alive");
    }
}

/// Checks concurrent snapshots stay valid, coherent and monotone.
void concurrent_publication_and_reclamation() {
    constexpr std::size_t kReaders = 8;
    constexpr std::uint64_t kGenerations = 10000;
    Publication publication;
    publication.publish(take(Publication::prepare(std::make_shared<const Generation>(0))));
    std::barrier start(static_cast<std::ptrdiff_t>(kReaders + 1));
    std::atomic<bool> done{false};
    std::atomic<bool> failed{false};
    std::atomic<std::uint64_t> acquired{0};
    std::array<std::jthread, kReaders> readers;
    for (auto& reader : readers) {
        reader = std::jthread([&] {
            std::uint64_t previous = 0;
            start.arrive_and_wait();
            do {
                const auto value = publication.snapshot();
                if (!value) {
                    if (value.error().code != glifistore::ErrorCode::busy) {
                        failed.store(true, std::memory_order_relaxed);
                    }
                    continue;
                }
                if ((*value)->sequence < previous || !coherent(**value)) {
                    failed.store(true, std::memory_order_relaxed);
                }
                previous = (*value)->sequence;
                acquired.fetch_add(1, std::memory_order_relaxed);
            } while (!done.load(std::memory_order_acquire));
        });
    }
    start.arrive_and_wait();
    for (std::uint64_t sequence = 1; sequence <= kGenerations; ++sequence) {
        publication.publish(take(Publication::prepare(std::make_shared<const Generation>(sequence))));
        require(publication.retired_count_for_writer() <= Publication::reader_capacity(),
                "concurrent retired-node bound");
    }
    done.store(true, std::memory_order_release);
    for (auto& reader : readers) {
        reader.join();
    }
    require(!failed.load() && acquired.load() >= kReaders,
            "concurrent snapshots stay valid, coherent and monotone");
    require(take(publication.snapshot())->sequence == kGenerations, "final generation remains published");
}

} // namespace

/// Runs retained-candidate, hazard and publication race schedules.
int main() {
    try {
        ownership_and_terminal_lifetime();
        barrier_controlled_readers();
        controlled_acquisition(ReaderPause::before_hazard);
        controlled_acquisition(ReaderPause::before_validation);
        controlled_acquisition(ReaderPause::before_copy);
        claimed_null_slot_admission_and_reuse();
        paused_hazards_and_bounded_retirement();
        dense_hazard_membership_and_selective_reclamation();
        concurrent_publication_and_reclamation();
        require(Generation::live.load() == 0, "no generations leaked after publication teardown");
        std::cout << "immutable publication tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
