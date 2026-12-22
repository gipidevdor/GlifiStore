// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/primary_insert.hpp"

#include <array>
#include <chrono>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace paged = glifistore::storage::paged;
using glifistore::Result;
using glifistore::SqlType;
using glifistore::Value;
constexpr paged::PageRef ref{300, 123};
constexpr paged::Identity identity{67, 83};
constexpr paged::PrimaryIndexBinding binding{42, 3, SqlType::bigint};

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename Typed> constexpr bool is_leaf = std::is_same_v<Typed, paged::BigintPrimaryIndexEntry>;

template <typename Typed> class GenericScratch {
  public:
    Result<paged::PageImage> encode(std::span<const Typed> typed) {
        keys_.clear();
        entries_.clear();
        keys_.reserve(typed.size());
        entries_.reserve(typed.size());
        for (const auto& entry : typed) {
            if constexpr (is_leaf<Typed>) {
                keys_.emplace_back(entry.key);
                entries_.push_back({std::cref(keys_.back()), entry.row_id});
            } else {
                keys_.emplace_back(entry.minimum);
                entries_.push_back({std::cref(keys_.back()), entry.ref});
            }
        }
        if constexpr (is_leaf<Typed>) {
            return paged::encode_primary_index_leaf(ref, identity, binding, entries_);
        } else {
            return paged::encode_primary_index_branch(ref, identity, binding, 1, entries_);
        }
    }

  private:
    using Entry = std::conditional_t<is_leaf<Typed>, paged::PrimaryIndexEntry, paged::PrimaryIndexChild>;
    std::vector<Value> keys_;
    std::vector<Entry> entries_;
};

template <typename Typed> Result<paged::PageImage> encode_direct(std::span<const Typed> entries) {
    if constexpr (is_leaf<Typed>) {
        return paged::encode_bigint_primary_index_leaf(ref, identity, binding, entries);
    } else {
        return paged::encode_bigint_primary_index_branch(ref, identity, binding, 1, entries);
    }
}

template <typename Typed> void probe() {
    constexpr auto capacity = is_leaf<Typed> ? paged::kMaxBigintPrimaryIndexLeafEntries
                                             : paged::kMaxBigintPrimaryIndexBranchEntries;
    for (const auto count : std::array<std::size_t, 6>{2, 8, 32, 64, 256, capacity}) {
        std::vector<Typed> entries;
        entries.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            const auto key = index == 0 ? std::numeric_limits<std::int64_t>::min()
                             : index + 1 == count
                                 ? std::numeric_limits<std::int64_t>::max()
                                 : static_cast<std::int64_t>(index) - static_cast<std::int64_t>(count / 2);
            if constexpr (is_leaf<Typed>) {
                entries.push_back({key, std::numeric_limits<std::uint64_t>::max() - index});
            } else {
                entries.push_back({key, {paged::kMaxPageId - index, ref.birth - index % 2}});
            }
        }
        const std::span<const Typed> input(entries);
        GenericScratch<Typed> reused;
        const auto expected = reused.encode(input);
        const auto direct_check = encode_direct(input);
        require(expected && direct_check && *direct_check == *expected, "initial byte equivalence");
        const auto iterations = std::max<std::size_t>(300, 20000 / count);
        const auto measure = [&](auto encode) {
            std::int64_t elapsed = 0;
            for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
                const auto started = std::chrono::steady_clock::now();
                const auto image = encode();
                elapsed += std::chrono::duration_cast<std::chrono::nanoseconds>(
                               std::chrono::steady_clock::now() - started)
                               .count();
                require(image && *image == *expected, "every timed image exactly equals the generic oracle");
            }
            return elapsed;
        };
        const auto cold = [&] {
            GenericScratch<Typed> scratch;
            return scratch.encode(input);
        };
        const auto warm = [&] { return reused.encode(input); };
        const auto direct = [&] { return encode_direct(input); };
        for (std::size_t pair = 0; pair < 7; ++pair) {
            std::int64_t cold_ns;
            std::int64_t warm_ns;
            std::int64_t direct_ns;
            if (pair % 2 == 0) {
                cold_ns = measure(cold);
                warm_ns = measure(warm);
                direct_ns = measure(direct);
            } else {
                direct_ns = measure(direct);
                warm_ns = measure(warm);
                cold_ns = measure(cold);
            }
            std::cout << (is_leaf<Typed> ? "leaf" : "branch") << ',' << count << ',' << pair << ','
                      << iterations << ',' << cold_ns << ',' << warm_ns << ',' << direct_ns << ','
                      << iterations * 3 << '\n';
        }
    }
}

int main() {
    std::cout << "role,slots,pair,iterations,generic_cold_ns,generic_reused_ns,direct_ns,exact_images\n";
    probe<paged::BigintPrimaryIndexEntry>();
    probe<paged::BigintPrimaryIndexChild>();
}
