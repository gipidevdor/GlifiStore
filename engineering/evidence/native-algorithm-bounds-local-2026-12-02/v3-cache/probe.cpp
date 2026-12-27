#include "storage/paged/file.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace paged = glifistore::storage::paged;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void fixture(const std::filesystem::path& path, std::uint64_t pages) {
    const paged::Identity identity{12, 144};
    const paged::Anchor root{1, pages + 2, identity, {1, 1}};
    const auto anchor = take(paged::encode_anchor(root));
    const auto root_page =
        take(paged::encode_root_set(root, {.generation = 1, .high_water = pages + 2, .catalog = {2, 1}}));
    const auto catalog = take(paged::encode_page(paged::PageKind::catalog, {2, 1}, identity, {}));
    std::ofstream output(path, std::ios::binary);
    auto write = [&output](const paged::PageImage& image) {
        output.write(reinterpret_cast<const char*>(image.data()), static_cast<std::streamsize>(image.size()));
    };
    write(anchor);
    write(anchor);
    write(root_page);
    write(catalog);
    for (std::uint64_t ordinal = 0; ordinal < pages; ++ordinal) {
        const std::array payload{static_cast<std::byte>((ordinal + 3) % 251)};
        write(take(paged::encode_page(paged::PageKind::row, {ordinal + 3, 1}, identity, payload)));
    }
    output.close();
    if (!output) {
        throw std::runtime_error("fixture write failed");
    }
}

void measure(const std::filesystem::path& path, std::size_t frames, bool churn) {
    const std::size_t visits = churn ? 2048 : 16384;
    auto file = take(paged::File::open(path, {.cache_frames = frames}));
    std::vector<const std::byte*> warm_addresses;
    for (std::size_t index = 0; index < frames; ++index) {
        const auto pin = take(file->pin_page({index + 3, 1}, paged::PageKind::row));
        warm_addresses.push_back(pin.bytes().data());
    }
    std::vector<std::uint64_t> ids;
    std::uint64_t seed = 498756;
    for (std::size_t index = 0; index < visits; ++index) {
        seed = seed * 6364136223846793005ULL + 1;
        ids.push_back(3 + (churn ? (frames + index) % (frames + 1) : (seed >> 32) % frames));
    }
    std::uint64_t measured = 0;
    std::uint64_t expected = 0;
    const auto start = std::chrono::steady_clock::now();
    for (const auto id : ids) {
        const auto pin = take(file->pin_page({id, 1}, paged::PageKind::row));
        const auto bytes = pin.bytes();
        if (bytes.size() != paged::kPageBytes || (!churn && bytes.data() != warm_addresses[id - 3])) {
            throw std::runtime_error("page oracle failed");
        }
        measured += std::to_integer<std::uint64_t>(bytes[paged::kPageHeaderBytes]);
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    for (const auto id : ids) {
        expected += id % 251;
    }
    if (expected != measured) {
        throw std::runtime_error("payload oracle failed");
    }
    std::cout << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count() << ',' << visits << ','
              << measured << '\n';
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 4) {
            return 2;
        }
        const auto count = static_cast<std::size_t>(std::stoull(argv[3]));
        if (count == 0 || count > 4096) {
            return 2;
        }
        const std::string_view mode = argv[1];
        if (mode == "fixture") {
            fixture(argv[2], count + 1);
        } else if (mode == "hits" || mode == "churn") {
            measure(argv[2], count, mode == "churn");
        } else {
            return 2;
        }
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
