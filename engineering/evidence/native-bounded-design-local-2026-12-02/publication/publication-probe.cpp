#include "glifistore/concurrency/immutable_publication.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace glifistore::concurrency::detail {

struct ImmutablePublicationTestAccess {
    template <typename T, std::size_t Readers, std::size_t Attempts>
    static void protect(ImmutablePublication<T, Readers, Attempts>& owner, std::size_t index) {
        auto& slot = owner.hazards_[index];
        bool expected = false;
        if (!slot.claimed.compare_exchange_strong(expected, true)) {
            throw std::runtime_error("probe hazard slot was occupied");
        }
        auto* const current = owner.published_.load();
        slot.pointer.store(current);
        if (!current || owner.published_.load() != current) {
            throw std::runtime_error("probe hazard did not validate");
        }
    }

    template <typename T, std::size_t Readers, std::size_t Attempts>
    static void clear(ImmutablePublication<T, Readers, Attempts>& owner) {
        for (auto& slot : owner.hazards_) {
            slot.pointer.store(nullptr);
            slot.claimed.store(false);
        }
    }
};

} // namespace glifistore::concurrency::detail

namespace {

using Clock = std::chrono::steady_clock;
using Publication = glifistore::concurrency::ImmutablePublication<std::uint64_t>;
using Access = glifistore::concurrency::detail::ImmutablePublicationTestAccess;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("immutable publication diverged from the count and ownership oracle");
    }
}

void measure(std::size_t hazards, std::size_t batches) {
    constexpr std::size_t batch_size = 256;
    Publication publication;
    std::vector<std::weak_ptr<const std::uint64_t>> protected_values;
    publication.publish(take(Publication::prepare(std::make_shared<const std::uint64_t>(0))));
    for (std::size_t index = 0; index < hazards; ++index) {
        // The sparse control protects the final slot, past all the null observations.
        Access::protect(publication, Publication::reader_capacity() - 1 - index);
        protected_values.emplace_back(publication.current_for_writer());
        publication.publish(take(Publication::prepare(std::make_shared<const std::uint64_t>(index + 1))));
    }
    require(publication.retired_count_for_writer() == hazards);
    std::vector<Publication::Prepared> pending;
    pending.reserve(batch_size);
    Clock::duration elapsed{};
    std::uint64_t last = 0;
    for (std::size_t batch = 0; batch < batches; ++batch) {
        for (std::size_t item = 0; item < batch_size; ++item) {
            last = hazards + 1 + batch * batch_size + item;
            pending.push_back(take(Publication::prepare(std::make_shared<const std::uint64_t>(last))));
        }
        const auto start = Clock::now();
        for (auto& next : pending) {
            publication.publish(std::move(next));
        }
        elapsed += Clock::now() - start;
        pending.clear();
        require(publication.retired_count_for_writer() == hazards &&
                *publication.current_for_writer() == last);
        const auto snapshot = publication.snapshot();
        if (hazards == Publication::reader_capacity()) {
            require(!snapshot && snapshot.error().code == glifistore::ErrorCode::busy);
        } else {
            require(snapshot && **snapshot == last);
        }
    }
    for (const auto& value : protected_values) {
        require(!value.expired());
    }
    Access::clear(publication);
    publication.publish(take(Publication::prepare(std::make_shared<const std::uint64_t>(last + 1))));
    require(publication.retired_count_for_writer() == 0);
    for (const auto& value : protected_values) {
        require(value.expired());
    }
    std::cout << hazards << ',' << batches * batch_size << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << ',' << last << '\n';
}

} // namespace

int main() try {
    measure(0, 1024);
    measure(1, 512);
    measure(16, 128);
    measure(31, 64);
    measure(32, 64);
    measure(63, 32);
    measure(64, 32);
    measure(Publication::reader_capacity(), 16);
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
