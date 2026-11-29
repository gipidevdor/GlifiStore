#include "glifistore/concurrency/immutable_publication.hpp"

#include <array>
#include <atomic>
#include <barrier>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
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
        Guard(ImmutablePublication<T, Readers, Attempts>& owner, std::size_t index) noexcept
            : owner_(&owner), index_(index) {}

        Guard(Guard&& other) noexcept : owner_(std::exchange(other.owner_, nullptr)), index_(other.index_) {}

        Guard& operator=(Guard&& other) noexcept {
            if (this != &other) {
                release();
                owner_ = std::exchange(other.owner_, nullptr);
                index_ = other.index_;
            }
            return *this;
        }

        ~Guard() {
            release();
        }

        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;

        const T& value() const {
            return ImmutablePublicationTestAccess::protected_value(*owner_, index_);
        }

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

    template <typename T, std::size_t Readers, std::size_t Attempts>
    static Guard<T, Readers, Attempts> protect(ImmutablePublication<T, Readers, Attempts>& owner,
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
        Guard<T, Readers, Attempts> guard(owner, index);
        auto* const current = owner.published_.load(std::memory_order_seq_cst);
        slot.pointer.store(current, std::memory_order_seq_cst);
        if (!current || current != owner.published_.load(std::memory_order_seq_cst)) {
            throw std::runtime_error("test hazard could not validate its generation");
        }
        return guard;
    }

  private:
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static void release(ImmutablePublication<T, Readers, Attempts>& owner, std::size_t index) noexcept {
        owner.hazards_[index].pointer.store(nullptr, std::memory_order_seq_cst);
        owner.hazards_[index].claimed.store(false, std::memory_order_seq_cst);
    }

    template <typename T, std::size_t Readers, std::size_t Attempts>
    static const T& protected_value(ImmutablePublication<T, Readers, Attempts>& owner, std::size_t index) {
        return *owner.hazards_[index].pointer.load(std::memory_order_seq_cst)->value;
    }
};

} // namespace glifistore::concurrency::detail

namespace {

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct Generation {
    inline static std::atomic<std::int64_t> live{0};
    const std::uint64_t sequence;
    const std::array<std::uint64_t, 4> check;

    explicit Generation(std::uint64_t value) : sequence(value), check{value, value, value, value} {
        live.fetch_add(1, std::memory_order_relaxed);
    }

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

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

bool coherent(const Generation& value) {
    for (const auto element : value.check) {
        if (element != value.sequence) {
            return false;
        }
    }
    return true;
}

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

int main() {
    try {
        ownership_and_terminal_lifetime();
        barrier_controlled_readers();
        paused_hazards_and_bounded_retirement();
        concurrent_publication_and_reclamation();
        require(Generation::live.load() == 0, "no generations leaked after publication teardown");
        std::cout << "immutable publication tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
