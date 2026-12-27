// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/snapshot_file.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include <sys/resource.h>

namespace {

using glifistore::storage::kSnapshotPageBytes;
using glifistore::storage::Snapshot;
using glifistore::storage::SnapshotFile;

/// The fixture distinguishes offsets within and between logical pages.
std::byte expected_byte(std::size_t offset) {
  return static_cast<std::byte>((offset ^ (offset >> 8U) ^ (offset >> 16U)) &
                                0xFFU);
}

/// Report a checked storage result without accepting a partial observation.
template <class T> T take(glifistore::Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

/// Make the canonical fixture once outside the timed work.
void create(const std::filesystem::path &file, std::size_t bytes) {
  auto owner = take(SnapshotFile::open(file));
  Snapshot snapshot{1, std::vector<std::byte>(bytes)};
  for (std::size_t offset = 0; offset < bytes; ++offset) {
    snapshot.payload[offset] = expected_byte(offset);
  }
  if (auto committed = owner->commit_owned(std::move(snapshot)); !committed) {
    throw std::runtime_error(committed.error().message);
  }
}

/// Open in a fresh process, then verify every byte and final-page padding.
void observe(const std::filesystem::path &file, std::size_t bytes) {
  const auto start = std::chrono::steady_clock::now();
  auto owner = take(SnapshotFile::open(file));
  const auto stop = std::chrono::steady_clock::now();
  struct rusage usage{};
  if (::getrusage(RUSAGE_SELF, &usage) != 0) {
    throw std::runtime_error("getrusage failed");
  }
  const auto layout = take(owner->layout());
  if (layout.generation != 1 || layout.payload_bytes != bytes) {
    throw std::runtime_error("checkpoint layout differs");
  }
  std::array<std::byte, kSnapshotPageBytes> page;
  for (std::size_t offset = 0; offset < bytes; offset += kSnapshotPageBytes) {
    if (auto read = owner->read_page(offset / kSnapshotPageBytes,
                                     layout.generation, page);
        !read) {
      throw std::runtime_error(read.error().message);
    }
    const auto count = std::min(bytes - offset, page.size());
    for (std::size_t index = 0; index < page.size(); ++index) {
      const auto expected =
          index < count ? expected_byte(offset + index) : std::byte{};
      if (page[index] != expected) {
        throw std::runtime_error("checkpoint bytes differ");
      }
    }
  }
  const auto duration =
      std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start)
          .count();
  std::cout << duration << ',' << usage.ru_maxrss << '\n';
}

} // namespace

int main(int argc, char **argv) try {
  if (argc != 4) {
    return 2;
  }
  const std::string_view mode = argv[1];
  const std::string_view size = argv[3];
  std::size_t bytes = 0;
  const auto parsed = std::from_chars(size.begin(), size.end(), bytes);
  if (parsed.ec != std::errc{} || parsed.ptr != size.end() ||
      bytes > 320U * 1024U * 1024U) {
    return 2;
  }
  if (mode == "create") {
    create(argv[2], bytes);
  } else if (mode == "open") {
    observe(argv[2], bytes);
  } else {
    return 2;
  }
  return 0;
} catch (const std::exception &fault) {
  std::cerr << fault.what() << '\n';
  return 1;
}
