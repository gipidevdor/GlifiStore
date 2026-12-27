// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <utility>

namespace {
constexpr std::size_t kIterations = 20'000;

/// Time repeated calls to one checksum operation on a retained zero page.
[[nodiscard]] auto elapsed(const auto &checksum) {
  std::uint64_t total = 0;
  const auto start = std::chrono::steady_clock::now();
  for (std::size_t count = 0; count < kIterations; ++count) {
    total += checksum();
  }
  const auto stop = std::chrono::steady_clock::now();
  return std::pair{
      std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start)
          .count(),
      total};
}
} // namespace

/// Compare each timed route against the portable checksum and alternate the
/// pair order.
int main() {
  using glifistore::storage::detail::storage_crc32c;
  using glifistore::storage::detail::storage_crc32c_advance_zeroes;
  constexpr std::array<std::byte, 32768> zeroes{};
  std::cout << "bytes,pair,first,iterations,prior_ns,candidate_ns,crc\n";
  for (const auto size : std::array<std::size_t, 4>{4096, 8192, 16384, 32768}) {
    const auto page = std::span{zeroes}.first(size);
    const auto expected = glifistore::core::crc32c(page);
    const auto scan = [&] { return storage_crc32c(page); };
    const auto advance = [&] {
      return ~storage_crc32c_advance_zeroes(~std::uint32_t{0}, size);
    };
    if (scan() != expected || advance() != expected) {
      return 1;
    }
    for (std::size_t pair = 0; pair < 9; ++pair) {
      const bool scan_first = pair % 2 == 0;
      const auto first = scan_first ? elapsed(scan) : elapsed(advance);
      const auto second = scan_first ? elapsed(advance) : elapsed(scan);
      if (first.first <= 0 || second.first <= 0 ||
          expected * std::uint64_t{kIterations} != first.second ||
          first.second != second.second) {
        return 1;
      }
      const auto before = scan_first ? first.first : second.first;
      const auto after = scan_first ? second.first : first.first;
      std::cout << size << ',' << pair << ','
                << (scan_first ? "prior" : "candidate") << ',' << kIterations
                << ',' << before << ',' << after << ',' << expected << '\n';
    }
  }
}
