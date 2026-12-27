// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "allocation_failure.hpp"
#include "glifistore/concurrency/immutable_publication.hpp"
#include "storage/paged/epochs.hpp"

#include <barrier>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace {

using glifistore::ErrorCode;
namespace paged = glifistore::storage::paged;
constexpr paged::Identity kIdentity{5, 6};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

struct Root {
    paged::Anchor anchor;
    paged::RootSet roots;
};

/// Derives a unique anchor and root reference from the requested generation.
Root named_root(std::uint64_t generation) {
    const auto high_water = generation + 10;
    return {{generation, high_water, kIdentity, {high_water, generation}},
            {.generation = generation, .high_water = high_water, .catalog = {1, generation}}};
}

/// Checks identity and budget admission and verifies rejected registrations leave no live epoch.
void admission_and_lifetime() {
    const auto no_identity = paged::EpochRegistry::create({}, 4);
    const auto empty_limit = paged::EpochRegistry::create(kIdentity, 0);
    const auto excess_limit = paged::EpochRegistry::create(kIdentity, 4097);
    require(!no_identity && no_identity.error().code == ErrorCode::invalid_argument && !empty_limit &&
                empty_limit.error().code == ErrorCode::invalid_argument && !excess_limit &&
                excess_limit.error().code == ErrorCode::invalid_argument,
            "factory checks identity and the epoch budget");
    auto registry = take(paged::EpochRegistry::create(kIdentity, 1));
    require(!registry->oldest_live_generation(), "new registry has an empty floor");

    const auto expected = named_root(7);
    auto wrong_identity = expected.anchor;
    wrong_identity.identity = {3, 5};
    const auto foreign = registry->register_epoch(wrong_identity, expected.roots);
    auto wrong_extent = expected.roots;
    wrong_extent.high_water -= 1;
    const auto mismatched = registry->register_epoch(expected.anchor, wrong_extent);
    auto wrong_birth = expected.anchor;
    wrong_birth.root.birth -= 1;
    const auto stale = registry->register_epoch(wrong_birth, expected.roots);
    const auto invalid_zero = registry->register_epoch({0, 0, kIdentity, {}}, {.catalog = {2, 1}});
    require(!foreign && foreign.error().code == ErrorCode::invalid_argument && !mismatched &&
                mismatched.error().code == ErrorCode::invalid_argument && !stale &&
                stale.error().code == ErrorCode::invalid_argument && !invalid_zero &&
                invalid_zero.error().code == ErrorCode::invalid_argument &&
                !registry->oldest_live_generation(),
            "invalid descriptors preserve the empty registry");

    auto input = expected;
    const auto first = take(registry->register_epoch(input.anchor, input.roots));
    input.anchor = {};
    input.roots = {};
    require(first->anchor() == expected.anchor && first->roots().catalog == expected.roots.catalog &&
                registry->oldest_live_generation() == 7,
            "root registration owns its immutable descriptor and contributes the exact floor");
    const auto duplicate = registry->register_epoch(expected.anchor, expected.roots);
    const auto later = named_root(8);
    const auto exhausted = registry->register_epoch(later.anchor, later.roots);
    require(!duplicate && duplicate.error().code == ErrorCode::conflict && !exhausted &&
                exhausted.error().code == ErrorCode::busy && registry->oldest_live_generation() == 7,
            "duplicate and capacity rejection preserve the prior owner");
    registry.reset();
    require(first->anchor() == expected.anchor && first->roots().generation == 7,
            "a retained root descriptor outlives the registry");
}

/// Exhaust descriptor and diagnostic allocation, then retry against the surviving owner.
void allocation_failure_preserves_epochs() {
    const auto rejected_registry = [] {
        const glifistore::test::AllocationFailure cut;
        return paged::EpochRegistry::create(kIdentity, 2);
    }();
    require(!rejected_registry && rejected_registry.error().code == ErrorCode::limit &&
                rejected_registry.error().message.empty(),
            "registry allocation failure returns limit under sustained exhaustion");

    const auto registry = take(paged::EpochRegistry::create(kIdentity, 2));
    const auto prior = named_root(7);
    const auto retained = take(registry->register_epoch(prior.anchor, prior.roots));
    const auto candidate = named_root(8);
    const auto rejected_epoch = [&] {
        const glifistore::test::AllocationFailure cut;
        return registry->register_epoch(candidate.anchor, candidate.roots);
    }();
    require(!rejected_epoch && rejected_epoch.error().code == ErrorCode::limit &&
                rejected_epoch.error().message.empty() && retained->anchor() == prior.anchor &&
                registry->oldest_live_generation() == 7,
            "root allocation failure returns limit and preserves the retained epoch");

    const auto retried = take(registry->register_epoch(candidate.anchor, candidate.roots));
    require(retried->anchor() == candidate.anchor && registry->oldest_live_generation() == 7,
            "allocation rejection preserves the slot for retry");
}

/// Checks that retained readers keep the previous epoch registered after publication.
void publication_keeps_registered_roots() {
    using Publication = glifistore::concurrency::ImmutablePublication<paged::RootEpoch, 2>;
    const auto registry = take(paged::EpochRegistry::create(kIdentity, 2));
    Publication publication;
    auto initial = take(registry->register_epoch({0, 0, kIdentity, {}}, {}));
    auto prepared = take(Publication::prepare(std::move(initial)));
    require(registry->oldest_live_generation() == 0, "prepared ownership registers before publication");
    publication.publish(std::move(prepared));
    auto retained = take(publication.snapshot());

    const auto target = named_root(1);
    auto next = take(registry->register_epoch(target.anchor, target.roots));
    publication.publish(take(Publication::prepare(std::move(next))));
    const auto current = take(publication.snapshot());
    require(current->anchor().generation == 1 && retained->anchor().generation == 0 &&
                registry->oldest_live_generation() == 0,
            "retained readers keep the previous epoch registered after publication");
    retained.reset();
    require(registry->oldest_live_generation() == 1, "the final strong owner release raises the floor");
    const auto attempt = named_root(2);
    {
        auto cancelled = take(registry->register_epoch(attempt.anchor, attempt.roots));
        auto unpublished = take(Publication::prepare(std::move(cancelled)));
        require(static_cast<bool>(unpublished), "all publication ownership is prepared before visibility");
    }
    const auto retry = take(registry->register_epoch(attempt.anchor, attempt.roots));
    require(retry->anchor().generation == 2 && registry->oldest_live_generation() == 1,
            "a cancelled preparation releases the registration slot for retry");
}

/// Checks concurrent release permits either serial floor observation.
void concurrent_release_preserves_floor() {
    const auto registry = take(paged::EpochRegistry::create(kIdentity, 2));
    const auto later = named_root(9);
    const auto earlier = named_root(3);
    auto upper = take(registry->register_epoch(later.anchor, later.roots));
    auto lower = take(registry->register_epoch(earlier.anchor, earlier.roots));
    require(registry->oldest_live_generation() == 3,
            "floor follows generation order rather than insertion order");

    std::barrier start(2);
    std::jthread releasing([&start, root = std::move(lower)]() mutable {
        start.arrive_and_wait();
        root.reset();
    });
    start.arrive_and_wait();
    const auto observed = registry->oldest_live_generation();
    require(observed == 3 || observed == 9, "concurrent release permits either serial floor observation");
    const auto newest = named_root(10);
    {
        const auto concurrent = registry->register_epoch(newest.anchor, newest.roots);
        require(concurrent || concurrent.error().code == ErrorCode::busy,
                "admission during concurrent release may observe exhaustion");
    }
    releasing.join();
    require(registry->oldest_live_generation() == 9, "joined final release leaves the surviving generation");
    auto last = take(registry->register_epoch(newest.anchor, newest.roots));
    upper.reset();
    require(registry->oldest_live_generation() == 10, "admission reuses the expired entry");
    last.reset();
    require(!registry->oldest_live_generation(), "the empty observation follows all owner releases");
}

} // namespace

/// Runs reader registration and retirement eligibility across generations.
int main() {
    try {
        admission_and_lifetime();
        allocation_failure_preserves_epochs();
        publication_keeps_registered_roots();
        concurrent_release_preserves_floor();
        std::cout << "Paged bounded root epoch admission and lifetime passed\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
