// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "storage/paged/allocation.hpp"
#include "storage/paged/epochs.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace paged = glifistore::storage::paged;
namespace core = glifistore::core;
using glifistore::ErrorCode;
using glifistore::Result;

constexpr paged::Identity kIdentity{17, 31};
constexpr paged::Anchor kAnchor{9, 64, kIdentity, {64, 9}};
constexpr paged::RootSet kRoot{9, 64, {60, 8}, {61, 8}, {62, 9}, {4, 8}, 2};
constexpr std::array kReusable{paged::ReusableRange{10, 12}, paged::ReusableRange{16, 16}};
constexpr std::array kRetirement{paged::RetiredPage{{14, 3}, 7}, paged::RetiredPage{{25, 4}, 9}};

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Checks that allocation fails with the particular error required by the fixture.
template <typename T> void reject(const Result<T>& result, ErrorCode code, std::string_view message) {
    require(!result && result.error().code == code, message);
}

/// Checks that allocation leaf bodies match independent canonical fixtures.
void leaf_images() {
    const auto reusable = take(paged::encode_reusable_leaf(kAnchor, kRoot.reusable, kReusable));
    const auto retired = take(paged::encode_retirement_leaf(kAnchor, kRoot.retirement, kRetirement));
    const auto usable_body = std::span(reusable).subspan(paged::kPageHeaderBytes, 40);
    const auto retirement_body = std::span(retired).subspan(paged::kPageHeaderBytes, 56);
    std::array<std::byte, 40> expected_reusable{};
    expected_reusable[0] = std::byte{1};
    expected_reusable[4] = std::byte{2};
    expected_reusable[8] = std::byte{10};
    expected_reusable[16] = std::byte{12};
    expected_reusable[24] = std::byte{16};
    expected_reusable[32] = std::byte{16};
    std::array<std::byte, 56> expected_retirement{};
    expected_retirement[0] = std::byte{1};
    expected_retirement[4] = std::byte{2};
    expected_retirement[8] = std::byte{14};
    expected_retirement[16] = std::byte{3};
    expected_retirement[24] = std::byte{7};
    expected_retirement[32] = std::byte{25};
    expected_retirement[40] = std::byte{4};
    expected_retirement[48] = std::byte{9};
    require(std::ranges::equal(usable_body, expected_reusable) &&
                std::ranges::equal(retirement_body, expected_retirement),
            "allocation leaf bodies match independent canonical fixtures");
    require(
        std::ranges::equal(take(paged::decode_reusable_leaf(kAnchor, kRoot.reusable, reusable)), kReusable) &&
            std::ranges::equal(take(paged::decode_retirement_leaf(kAnchor, kRoot.retirement, retired)),
                               kRetirement),
        "round-trip allocation leaf records");
    reject(paged::decode_reusable_leaf(kAnchor, kRoot.reusable, retired), ErrorCode::corruption,
           "bound role and reference both matter");
    reject(paged::decode_reusable_leaf(kAnchor, {kRoot.reusable.id, 7}, reusable), ErrorCode::corruption,
           "reference to an older incarnation rejects");
    auto other = kAnchor;
    other.identity.high += 1;
    reject(paged::decode_reusable_leaf(other, kRoot.reusable, reusable), ErrorCode::corruption,
           "valid foreign page rejects");

    expected_reusable[6] = std::byte{1};
    const auto reserved =
        take(paged::encode_page(paged::PageKind::reusable, kRoot.reusable, kIdentity, expected_reusable));
    reject(paged::decode_reusable_leaf(kAnchor, kRoot.reusable, reserved), ErrorCode::corruption,
           "valid page CRC does not admit reserved role payload bytes");
    expected_reusable[6] = std::byte{};
    expected_reusable[24] = std::byte{13};
    const auto adjacent =
        take(paged::encode_page(paged::PageKind::reusable, kRoot.reusable, kIdentity, expected_reusable));
    reject(paged::decode_reusable_leaf(kAnchor, kRoot.reusable, adjacent), ErrorCode::corruption,
           "adjacent free extents must have a unique merged representation");
    expected_reusable[24] = std::byte{16};
    const auto trailing = take(paged::encode_page(paged::PageKind::reusable, kRoot.reusable, kIdentity,
                                                  std::span(expected_reusable).first(39)));
    reject(paged::decode_reusable_leaf(kAnchor, kRoot.reusable, trailing), ErrorCode::corruption,
           "record count must give the exact payload extent");
    expected_retirement[24] = std::byte{3};
    const auto impossible = take(
        paged::encode_page(paged::PageKind::retirement, kRoot.retirement, kIdentity, expected_retirement));
    reject(paged::decode_retirement_leaf(kAnchor, kRoot.retirement, impossible), ErrorCode::corruption,
           "first omitted generation must follow birth");
    reject(paged::encode_reusable_leaf(kAnchor, kRoot.reusable, std::array{paged::ReusableRange{61, 63}}),
           ErrorCode::invalid_argument, "a reusable page cannot declare itself free");
    reject(
        paged::encode_retirement_leaf(kAnchor, kRoot.retirement, std::array{paged::RetiredPage{{62, 7}, 9}}),
        ErrorCode::invalid_argument, "a retirement page cannot declare its own address pending");
}

/// Checks an empty database starts with the bounded tail at page one.
void private_claims() {
    constexpr paged::AllocationBudget budget{80, 10};
    const auto partial = take(paged::plan_allocation(kAnchor, kRoot, kReusable, kRetirement, 4, budget));
    const std::array partial_claims{paged::PageClaim{{4, 4}, paged::ClaimSource::credit},
                                    paged::PageClaim{{8, 8}, paged::ClaimSource::credit},
                                    paged::PageClaim{{10, 11}, paged::ClaimSource::reusable}};
    const std::array remaining{paged::ReusableRange{12, 12}, paged::ReusableRange{16, 16}};
    require(partial.generation == 10 && partial.high_water == 64 && partial.remaining_credits.empty() &&
                std::ranges::equal(partial.claims, partial_claims) &&
                std::ranges::equal(partial.remaining_reusable, remaining),
            "reuse begins at the admitted sources and leaves the exact residual intervals");

    const auto one = take(paged::plan_allocation(kAnchor, kRoot, kReusable, kRetirement, 1, budget));
    require(one.remaining_credits.size() == 1 && one.remaining_credits.front() == 8 &&
                std::ranges::equal(one.remaining_reusable, kReusable),
            "claiming one reserve preserves the residual credits and both intervals");

    const auto extension = take(paged::plan_allocation(kAnchor, kRoot, kReusable, kRetirement, 9, budget));
    require(extension.high_water == 67 && extension.remaining_reusable.empty() &&
                extension.remaining_credits.empty() && extension.claims.size() == 5 &&
                extension.claims.back() == paged::PageClaim{{65, 67}, paged::ClaimSource::tail},
            "remaining requests extend with one exact tail, skipping pending retirement");

    auto wrong = kRoot;
    wrong.reusable = {};
    reject(paged::plan_allocation(kAnchor, wrong, kReusable, kRetirement, 7, budget),
           ErrorCode::invalid_argument, "a supplied ledger must name the corresponding root role");
    for (const auto overlap : {std::uint64_t{4}, std::uint64_t{14}, std::uint64_t{60}, std::uint64_t{64}}) {
        reject(paged::plan_allocation(kAnchor, kRoot, std::array{paged::ReusableRange{overlap, overlap}},
                                      kRetirement, 7, budget),
               ErrorCode::invalid_argument, "free addresses exclude credits, retirement and live roots");
    }
    const std::array duplicate_credit{paged::RetiredPage{{8, 4}, 9}};
    reject(paged::plan_allocation(kAnchor, kRoot, kReusable, duplicate_credit, 7, budget),
           ErrorCode::invalid_argument, "retired addresses exclude credits");
    reject(paged::plan_allocation(kAnchor, kRoot, kReusable, kRetirement, 7, {64, 10}), ErrorCode::limit,
           "pending retirement cannot compensate for a full tail");
    reject(paged::plan_allocation(kAnchor, kRoot, kReusable, kRetirement, 4, {80, 3}), ErrorCode::limit,
           "WAL frame budget accounts for recycled addresses");
    reject(paged::plan_allocation(kAnchor, kRoot, kReusable, kRetirement, 1, {63, 10}), ErrorCode::limit,
           "target cannot shrink the admitted base extent");

    constexpr paged::Anchor empty{0, 0, kIdentity, {}};
    const auto initial = take(paged::plan_allocation(empty, {}, {}, {}, 3, {3, 3}));
    require(initial.generation == 1 && initial.high_water == 3 && initial.claims.size() == 1 &&
                initial.claims.front() == paged::PageClaim{{1, 3}, paged::ClaimSource::tail},
            "an empty database starts with the bounded tail at page one");
    constexpr auto max_generation = std::numeric_limits<std::uint64_t>::max();
    constexpr paged::Anchor exhausted{max_generation, 1, kIdentity, {1, max_generation}};
    reject(paged::plan_allocation(exhausted, {max_generation, 1, {}, {}, {}, {}, 0}, {}, {}, 1, {2, 1}),
           ErrorCode::limit, "a positive generation cannot wrap");
}

/// Checks the exact retired page becomes eligible at its first omitted generation.
void private_reclamation() {
    constexpr std::array ranges{paged::ReusableRange{10, 12}, paged::ReusableRange{14, 16}};
    constexpr std::array pending{paged::RetiredPage{{13, 3}, 7}, paged::RetiredPage{{25, 4}, 9}};
    constexpr std::array drained{pending[0].ref, pending[1].ref};
    const std::array protected_horizons{paged::ReuseHorizon{6, std::nullopt, std::nullopt},
                                        paged::ReuseHorizon{9, 6, std::nullopt},
                                        paged::ReuseHorizon{9, 9, 6}};
    for (const auto horizon : protected_horizons) {
        const auto held = take(paged::plan_reclamation(kAnchor, kRoot, ranges, pending, horizon, drained, 2));
        require(held.generation == 9 && held.reclaimed == 0 && std::ranges::equal(held.reusable, ranges) &&
                    std::ranges::equal(held.retirement, pending),
                "each protected durable or in-memory horizon independently blocks reclamation");
    }
    const auto one = take(paged::plan_reclamation(kAnchor, kRoot, ranges, pending, {9, 9, {}}, drained, 1));
    require(one.generation == 10 && one.reclaimed == 1 && one.reusable.size() == 1 &&
                one.reusable.front() == paged::ReusableRange{10, 16} && one.retirement.size() == 1 &&
                one.retirement.front() == pending[1],
            "one permitted reclaim joins both adjacent intervals and leaves the remaining ledger unmodified");
    const auto all = take(paged::plan_reclamation(kAnchor, kRoot, ranges, pending, {9, {}, {}}, drained, 2));
    require(all.generation == 10 && all.reclaimed == 2 && all.retirement.empty() &&
                std::ranges::equal(all.reusable,
                                   std::array{paged::ReusableRange{10, 16}, paged::ReusableRange{25, 25}}),
            "the exact retired page becomes eligible at its first omitted generation");
    const auto pinned = take(paged::plan_reclamation(kAnchor, kRoot, ranges, pending, {9, {}, {}}, {}, 2));
    require(pinned.generation == 9 && pinned.reclaimed == 0,
            "durable horizon alone cannot authorize an address lacking pin and I/O drainage");
    reject(paged::plan_reclamation(kAnchor, kRoot, ranges, pending, {9, {}, {}},
                                   std::array{paged::PageRef{13, 4}}, 2),
           ErrorCode::invalid_argument, "a drain witness must match the retired incarnation");
    reject(paged::plan_reclamation(kAnchor, kRoot, ranges, pending, {9, {}, {}},
                                   std::array{pending[1].ref, pending[0].ref}, 0),
           ErrorCode::invalid_argument, "bounded maintenance still checks the exact ordered witnesses");
    reject(paged::plan_reclamation(kAnchor, kRoot, ranges, pending, {9, {}, 10}, drained, 2),
           ErrorCode::invalid_argument, "a future recovery dependency cannot admit reclamation");
    constexpr auto max_generation = std::numeric_limits<std::uint64_t>::max();
    auto final_anchor = kAnchor;
    final_anchor.generation = max_generation;
    final_anchor.root.birth = max_generation;
    auto final_root = kRoot;
    final_root.generation = max_generation;
    reject(paged::plan_reclamation(final_anchor, final_root, ranges, pending, {max_generation, {}, {}},
                                   drained, 2),
           ErrorCode::limit, "a nonempty reclamation cannot wrap the final committed generation");
}

/// Checks interleaved ordered ranges and sparse witnesses produce the exact bounded successor.
void interleaved_reclamation() {
    constexpr paged::Anchor anchor{9, 3005, kIdentity, {3005, 9}};
    constexpr paged::RootSet root{9, 3005, {3002, 8}, {3003, 8}, {3004, 9}, {4, 8}, 2};
    constexpr std::size_t count = 512;
    constexpr std::size_t budget = 11;
    std::array<paged::ReusableRange, count> reusable{};
    std::array<paged::RetiredPage, count> retirement{};
    std::array<paged::ReusableRange, count> expected_reusable{};
    std::vector<paged::RetiredPage> expected_retirement;
    std::vector<paged::PageRef> drained;
    std::size_t released = 0;
    for (std::size_t index = 0; index < count; ++index) {
        const auto first = 20 + 4 * index;
        const auto retired = index % 2 == 0 ? 7U : 9U;
        reusable[index] = {first, first + 1};
        retirement[index] = {{first + 2, 3}, retired};
        if (index % 3 == 2) {
            drained.push_back(retirement[index].ref);
            if (retired <= 8 && released < budget) {
                ++released;
                expected_reusable[index] = {first, first + 2};
                continue;
            }
        }
        expected_reusable[index] = reusable[index];
        expected_retirement.push_back(retirement[index]);
    }

    const auto plan =
        take(paged::plan_reclamation(anchor, root, reusable, retirement, {8, {}, {}}, drained, budget));
    require(plan.generation == 10 && plan.reclaimed == budget &&
                std::ranges::equal(plan.reusable, expected_reusable) &&
                std::ranges::equal(plan.retirement, expected_retirement),
            "interleaved ordered ranges and sparse witnesses produce the exact bounded successor");

    auto invalid_witness = drained;
    ++invalid_witness.back().birth;
    const auto bad_drain =
        paged::plan_reclamation(anchor, root, reusable, retirement, {8, {}, {}}, invalid_witness, 1);
    require(!bad_drain && bad_drain.error().code == ErrorCode::invalid_argument &&
                bad_drain.error().message == "invalid paged retirement drain witness",
            "the first wrong incarnation remains visible after the release budget fills");

    auto overlapping = retirement;
    overlapping.back().ref.id = reusable.back().last;
    const auto bad_retirement = paged::plan_allocation(anchor, root, reusable, overlapping, 1, {3005, 1});
    require(!bad_retirement && bad_retirement.error().code == ErrorCode::invalid_argument &&
                bad_retirement.error().message == "invalid paged allocation partition",
            "a late retirement cannot overlap an available range endpoint");
    auto credit_overlap = root;
    credit_overlap.credits[1] = reusable.back().first;
    const auto bad_credit =
        paged::plan_allocation(anchor, credit_overlap, reusable, retirement, 1, {3005, 1});
    require(!bad_credit && bad_credit.error().code == ErrorCode::invalid_argument &&
                bad_credit.error().message == "invalid paged allocation partition",
            "advancing credit checks still reject late reusable overlaps");
}

/// Checks registered historical root protects its later retirement entries.
void epoch_protects_reclamation() {
    auto registry = take(paged::EpochRegistry::create(kIdentity, 2));
    constexpr paged::Anchor historical{6, 32, kIdentity, {32, 6}};
    auto reader = take(registry->register_epoch(historical, {6, 32, {}, {}, {}, {}, 0}));
    const auto current = take(registry->register_epoch(kAnchor, kRoot));
    const std::array drained{kRetirement[0].ref, kRetirement[1].ref};
    const auto propose = [&] {
        return take(paged::plan_reclamation(kAnchor, kRoot, kReusable, kRetirement,
                                            {9, registry->oldest_live_generation(), {}}, drained, 2));
    };
    require(propose().reclaimed == 0, "registered historical root protects its later retirement entries");
    reader.reset();
    const auto released = propose();
    require(released.reclaimed == 2 && released.generation == 10 && current->anchor() == kAnchor,
            "final historical release changes the admissible maintenance plan without advancing its owner");
}

} // namespace

/// Runs reserved address, allocation leaf and reclamation planning cases.
int main() try {
    leaf_images();
    private_claims();
    private_reclamation();
    interleaved_reclamation();
    epoch_protects_reclamation();
    std::cout << "paged allocation tests passed\n";
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
