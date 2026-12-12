#include "storage/v3/file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace v3 = glifistore::storage::v3;

template <typename T> T take(glifistore::Result<T> result) {
  if (!result) {
    throw std::runtime_error(result.error().message);
  }
  return std::move(*result);
}

void require(bool checked, const char *message) {
  if (!checked) {
    throw std::runtime_error(message);
  }
}

struct Scratch {
  std::filesystem::path path;

  explicit Scratch(const std::filesystem::path &parent)
      : path(parent /
             ("v3-commit-" + std::to_string(std::chrono::steady_clock::now()
                                                .time_since_epoch()
                                                .count()))) {
    require(std::filesystem::create_directory(path),
            "could not create isolated probe directory");
  }

  ~Scratch() {
    std::error_code ignored;
    std::filesystem::remove_all(path, ignored);
  }
};

void measure(const std::filesystem::path &parent, std::size_t frames) {
  const Scratch scratch(parent);
  const auto path = scratch.path / "main.gsdb";
  const v3::Identity identity{101, 314159};
  const v3::Anchor anchor{1, frames, identity, {frames, 1}};
  const v3::RootSet root{1, frames, {1, 1}, {}, {}, {}, 0};
  std::array<std::byte, v3::kPagePayloadBytes> payload;
  std::vector<v3::PageImage> images;
  images.reserve(frames);
  for (std::size_t id = 1; id < frames; ++id) {
    for (std::size_t index = 0; index < payload.size(); ++index) {
      payload[index] = static_cast<std::byte>((index * 17 + id * 13) % 251);
    }
    images.push_back(take(
        v3::encode_page(id == 1 ? v3::PageKind::catalog : v3::PageKind::row,
                        {id, 1}, identity, payload)));
  }
  images.push_back(take(v3::encode_root_set(anchor, root)));
  auto owner = take(v3::File::create(path, identity));
  const auto start = std::chrono::steady_clock::now();
  const auto committed = owner->commit(anchor, images);
  const auto elapsed = std::chrono::steady_clock::now() - start;
  require(committed.has_value(), "prepared v3 commit did not succeed");
  require(take(owner->anchor()) == anchor, "commit did not advance the owner");
  owner.reset();
  const auto reopened = take(v3::File::open(path));
  require(take(reopened->anchor()) == anchor,
          "reopen disagrees with the acknowledged anchor");
  auto wal = path;
  wal += ".wal";
  require(std::filesystem::file_size(wal) == 0,
          "successful commit left WAL bytes");
  require(std::filesystem::file_size(path) ==
              v3::kDataOffset + frames * v3::kPageBytes,
          "successful commit has wrong main extent");
  std::ifstream main(path, std::ios::binary);
  main.seekg(static_cast<std::streamoff>(v3::kDataOffset));
  v3::PageImage observed;
  for (const auto &expected : images) {
    main.read(reinterpret_cast<char *>(observed.data()),
              static_cast<std::streamsize>(observed.size()));
    require(main.good() && observed == expected,
            "stored after-image differs from submitted bytes");
  }
  std::cout
      << frames << ','
      << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count()
      << '\n';
}

} // namespace

int main(int argc, char **argv) {
  try {
    require(argc == 2,
            "usage: storage-v3-commit-probe EXISTING_SCRATCH_DIRECTORY");
    for (const auto frames : {128U, 1024U}) {
      measure(argv[1], frames);
    }
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
