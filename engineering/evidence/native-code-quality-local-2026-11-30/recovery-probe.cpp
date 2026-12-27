#include "glifistore/core/codec.hpp"
#include "storage/v3/file.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace v3 = glifistore::storage::v3;

template <typename T> T checked(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void write(std::ofstream& stream, std::span<const std::byte> bytes) {
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

void expect(std::ifstream& stream, const v3::PageImage& expected) {
    v3::PageImage bytes;
    stream.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    require(stream.good() && bytes == expected, "data mismatch");
}

int main(int argc, char** argv) try {
    require(argc == 4, "usage: probe directory frames repeats");
    const auto frames = std::stoull(argv[2]);
    const auto repeats = std::stoull(argv[3]);
    require(frames >= 4 && frames <= 2048 && repeats <= 20, "bad probe bounds");

    const std::filesystem::path path = std::filesystem::path{argv[1]} / "replay.gsdb";
    auto wal_path = path;
    wal_path += ".wal";
    const v3::Identity identity{0x12345678, 0x987654321};
    const v3::Anchor base{0, 0, identity, {}};
    const v3::Anchor target{1, frames, identity, {frames / 2, 1}};
    const auto base_anchor = checked(v3::encode_anchor(base));
    const auto target_anchor = checked(v3::encode_anchor(target));
    const auto header = checked(v3::encode_wal_header({base, target, frames}));
    const auto root = checked(v3::encode_root_set(target, {1, frames, {frames, 1}, {}, {}, {}, 0}));

    std::vector<v3::PageImage> pages;
    std::vector<v3::WalFrameImage> archived;
    pages.reserve(frames);
    archived.reserve(frames);
    glifistore::core::Crc32c ordered;
    ordered.update(header);
    for (std::uint64_t id = 1; id <= frames; ++id) {
        const auto kind = id == frames ? v3::PageKind::catalog : v3::PageKind::row;
        const std::array body{static_cast<std::byte>(id & 255), std::byte{0xe6}};
        pages.push_back(id == target.root.id ? root
                                             : checked(v3::encode_page(kind, {id, 1}, identity, body)));
        archived.push_back(checked(v3::encode_wal_frame(pages.back(), target)));
        ordered.update(archived.back());
    }
    const auto footer = checked(v3::encode_wal_footer({1, frames, ordered.checksum()}));

    for (std::uint64_t run = 0; run < repeats; ++run) {
        {
            std::ofstream main{path, std::ios::binary | std::ios::trunc};
            write(main, base_anchor);
            write(main, base_anchor);
            main.close();
            require(main.good(), "write base main");
            std::ofstream log{wal_path, std::ios::binary | std::ios::trunc};
            write(log, header);
            for (const auto& frame : archived) {
                write(log, frame);
            }
            write(log, footer);
            log.close();
            require(log.good(), "write complete log");
        }
        const auto start = std::chrono::steady_clock::now();
        auto opened = checked(v3::File::open(path));
        const auto end = std::chrono::steady_clock::now();
        require(checked(opened->anchor()) == target &&
                    checked(opened->root_set()).catalog == v3::PageRef{frames, 1},
                "root mismatch");
        opened.reset();
        {
            std::ifstream main{path, std::ios::binary};
            expect(main, target_anchor);
            expect(main, target_anchor);
            for (const auto& page : pages) {
                expect(main, page);
            }
            require(main.peek() == std::char_traits<char>::eof() && std::filesystem::file_size(wal_path) == 0,
                    "unexpected file extent");
        }
        std::cout << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << '\n';
    }
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
