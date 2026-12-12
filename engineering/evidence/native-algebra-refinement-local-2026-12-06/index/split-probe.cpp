// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/index/branch_page.hpp"
#include "storage/index/leaf_page.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::storage::detail::BranchSeparator;
using glifistore::storage::detail::build_index_branch;
using glifistore::storage::detail::encode_ordered_index_leaf;
using glifistore::storage::detail::IndexLeafEntry;
using glifistore::storage::detail::insert_split_index_leaf;
using glifistore::storage::detail::kIndexLeafEntryOverhead;
using glifistore::storage::detail::kIndexPageHeaderBytes;
using glifistore::storage::detail::split_index_branch;

constexpr std::size_t kBatch = 64;
constexpr std::size_t kSamples = 7;

template <typename T> T take(glifistore::Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  if constexpr (!std::same_as<T, void>) {
    return std::move(*result);
  }
}

struct PagePair {
  std::vector<std::byte> left;
  std::vector<std::byte> right;
  std::size_t reported_pivot = 0;
};

std::vector<std::byte> key(std::size_t ordinal, std::size_t bytes) {
  std::vector<std::byte> result(bytes, std::byte{0x9d});
  result[0] = static_cast<std::byte>(ordinal / 256);
  result[1] = static_cast<std::byte>(ordinal % 256);
  return result;
}

/// Exhaustively recompute each side independently of the timed partition
/// planner.
std::size_t reference_boundary(std::span<const std::size_t> weights,
                               std::size_t capacity, std::size_t omitted) {
  auto best = weights.size();
  auto score = std::numeric_limits<std::size_t>::max();
  for (std::size_t cut = 1; cut + omitted < weights.size(); ++cut) {
    const auto left = weights.first(cut);
    const auto right = weights.subspan(cut + omitted);
    const auto left_bytes =
        std::accumulate(left.begin(), left.end(), std::size_t{0});
    const auto right_bytes =
        std::accumulate(right.begin(), right.end(), std::size_t{0});
    const auto imbalance =
        std::max(left_bytes, right_bytes) - std::min(left_bytes, right_bytes);
    if (std::max(left_bytes, right_bytes) <= capacity && imbalance < score) {
      best = cut;
      score = imbalance;
    }
  }
  if (best == weights.size()) {
    throw std::runtime_error("benchmark fixture has no feasible split");
  }
  return best;
}

std::uint64_t image_digest(std::span<const std::byte> page) noexcept {
  std::uint64_t digest = 14695981039346656037ULL;
  for (const auto byte : page) {
    digest = (digest ^ std::to_integer<std::uint8_t>(byte)) * 1099511628211ULL;
  }
  return digest;
}

/// Time only admitted split calls and compare every resulting byte outside the
/// interval.
template <typename Split>
  requires std::invocable<const Split &, PagePair &>
void observe(std::string_view kind, std::size_t count, std::size_t boundary,
             const PagePair &initial, const PagePair &expected,
             const Split &split) {
  std::vector<PagePair> batch(kBatch, initial);
  std::array<std::uint64_t, kSamples> durations{};
  for (std::size_t sample = 0; sample <= durations.size(); ++sample) {
    for (auto &pair : batch) {
      pair = initial;
    }
    const auto start = std::chrono::steady_clock::now();
    for (auto &pair : batch) {
      split(pair);
    }
    const auto stop = std::chrono::steady_clock::now();
    for (const auto &pair : batch) {
      if (pair.left != expected.left || pair.right != expected.right ||
          pair.reported_pivot != expected.reported_pivot) {
        throw std::runtime_error("split differs from exhaustive occupancy and "
                                 "page encoding oracles");
      }
    }
    if (sample != 0) {
      const auto nanoseconds =
          std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start);
      durations[sample - 1] = static_cast<std::uint64_t>(nanoseconds.count());
    }
  }
  std::ranges::sort(durations);
  std::cout << kind << ',' << initial.left.size() << ',' << count << ','
            << kBatch << ',' << durations[durations.size() / 2] << ','
            << boundary << ',' << image_digest(expected.left) << ','
            << image_digest(expected.right) << '\n';
}

void observe_branch(std::size_t page_bytes) {
  const auto count = page_bytes / 40;
  std::vector<std::vector<std::byte>> keys;
  keys.reserve(count);
  std::vector<BranchSeparator> separators;
  separators.reserve(count);
  std::vector<std::size_t> weights;
  weights.reserve(count);
  for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
    const auto width = 36 + ordinal % 13;
    keys.push_back(key(ordinal, width));
    separators.push_back({keys.back(), ordinal + 2});
    weights.push_back(width + 12);
  }
  const auto boundary =
      reference_boundary(weights, page_bytes - kIndexPageHeaderBytes, 1);
  const auto sequence = std::span{separators};
  const PagePair initial{std::vector<std::byte>(page_bytes, std::byte{0x62}),
                         std::vector<std::byte>(page_bytes, std::byte{0xc3})};
  auto expected = initial;
  take(build_index_branch(expected.left, 1, sequence.first(boundary)));
  take(build_index_branch(expected.right, separators[boundary].right_child,
                          sequence.subspan(boundary + 1)));
  expected.reported_pivot = boundary;
  observe("branch", count, boundary, initial, expected, [&](PagePair &pair) {
    pair.reported_pivot =
        take(split_index_branch(pair.left, pair.right, 1, separators));
  });
}

void observe_leaf(std::size_t page_bytes) {
  const auto count = page_bytes / 36;
  std::vector<std::vector<std::byte>> keys;
  keys.reserve(count);
  std::vector<IndexLeafEntry> entries;
  entries.reserve(count + 1);
  for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
    keys.push_back(key(ordinal * 2, 16 + ordinal % 13));
    entries.push_back({keys.back(), ordinal + 1});
  }
  const auto inserted_index = count / 2;
  const auto added_key = key(inserted_index * 2 - 1, 25);
  const IndexLeafEntry added{added_key, count + 1};
  PagePair initial{std::vector<std::byte>(page_bytes),
                   std::vector<std::byte>(page_bytes, std::byte{0xc3})};
  take(encode_ordered_index_leaf(initial.left, entries, 9));
  entries.insert(entries.begin() + static_cast<std::ptrdiff_t>(inserted_index),
                 added);
  std::vector<std::size_t> weights;
  weights.reserve(entries.size());
  for (const auto &entry : entries) {
    weights.push_back(kIndexLeafEntryOverhead + entry.key.size());
  }
  const auto boundary =
      reference_boundary(weights, page_bytes - kIndexPageHeaderBytes, 0);
  const auto sequence = std::span{entries};
  auto expected = initial;
  take(encode_ordered_index_leaf(expected.left, sequence.first(boundary), 8));
  take(
      encode_ordered_index_leaf(expected.right, sequence.subspan(boundary), 9));
  observe("leaf", entries.size(), boundary, initial, expected,
          [&](PagePair &pair) {
            take(insert_split_index_leaf(pair.left, pair.right, 8, added));
          });
}

} // namespace

int main() try {
  std::cout << "kind,page_bytes,entries,calls,batch_ns,boundary,left_digest,"
               "right_digest\n";
  for (const std::size_t page_bytes : {4096U, 16384U}) {
    observe_branch(page_bytes);
    observe_leaf(page_bytes);
  }
  return EXIT_SUCCESS;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
