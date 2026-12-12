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

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void write(std::ofstream& stream, std::span<const std::byte> bytes) {
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

template <std::size_t Size> void expect(std::ifstream& stream, const std::array<std::byte, Size>& expected) {
    std::array<std::byte, Size> bytes;
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    require(stream.good() && bytes == expected, "file bytes differ from oracle");
}

void require_end(std::ifstream& stream) {
    require(stream.peek() == std::char_traits<char>::eof(), "file extent differs from oracle");
}

void measure(const std::filesystem::path& directory, unsigned frames, unsigned samples) {
    const auto path = directory / "inspection.gsdb";
    auto wal_path = path;
    wal_path += ".wal";
    const v3::Identity identity{0x771b3, 0x28d9b};
    const v3::Anchor base{0, 0, identity, {}};
    const v3::Anchor target{1, frames, identity, {frames / 2, 1}};
    const auto base_image = take(v3::encode_anchor(base));
    const auto target_image = take(v3::encode_anchor(target));
    const auto header = take(v3::encode_wal_header({base, target, frames}));
    const auto root = take(v3::encode_root_set(target, {1, frames, {frames, 1}, {}, {}, {}, 0}));

    std::vector<v3::PageImage> pages;
    std::vector<v3::WalFrameImage> archived;
    pages.reserve(frames);
    archived.reserve(frames);
    glifistore::core::Crc32c ordered;
    ordered.update(header);
    for (std::uint64_t id = 1; id <= frames; ++id) {
        const auto kind = id == frames ? v3::PageKind::catalog : v3::PageKind::row;
        const std::array body{static_cast<std::byte>(id & 255), std::byte{0x3e}};
        pages.push_back(id == target.root.id ? root : take(v3::encode_page(kind, {id, 1}, identity, body)));
        archived.push_back(take(v3::encode_wal_frame(pages.back(), target)));
        ordered.update(archived.back());
    }
    const auto footer = take(v3::encode_wal_footer({1, frames, ordered.checksum()}));

    for (const bool reject : {true, false}) {
        if (reject) {
            archived.back().back() ^= std::byte{1};
        }
        for (unsigned sample = 0; sample <= samples; ++sample) {
            {
                std::ofstream main{path, std::ios::binary | std::ios::trunc};
                write(main, base_image);
                write(main, base_image);
                main.close();
                require(main.good(), "write base main");
                std::ofstream wal{wal_path, std::ios::binary | std::ios::trunc};
                write(wal, header);
                for (const auto& frame : archived) {
                    write(wal, frame);
                }
                write(wal, footer);
                wal.close();
                require(wal.good(), "write complete WAL");
            }
            const auto start = std::chrono::steady_clock::now();
            auto opened = v3::File::open(path);
            const auto duration = std::chrono::steady_clock::now() - start;
            if (reject) {
                require(!opened && opened.error().code == glifistore::ErrorCode::corruption &&
                            opened.error().message == "invalid v3 WAL frame prefix or checksum",
                        "late rejection differs from oracle");
                std::ifstream main{path, std::ios::binary};
                expect(main, base_image);
                expect(main, base_image);
                require_end(main);
                std::ifstream wal{wal_path, std::ios::binary};
                expect(wal, header);
                for (const auto& frame : archived) {
                    expect(wal, frame);
                }
                expect(wal, footer);
                require_end(wal);
            } else {
                auto owner = take(std::move(opened));
                require(take(owner->anchor()) == target &&
                            take(owner->root_set()).catalog == v3::PageRef{frames, 1},
                        "replayed root differs from oracle");
                owner.reset();
                std::ifstream main{path, std::ios::binary};
                expect(main, target_image);
                expect(main, target_image);
                for (const auto& page : pages) {
                    expect(main, page);
                }
                require_end(main);
                require(std::filesystem::file_size(wal_path) == 0, "WAL was not retired");
            }
            if (sample != 0) {
                std::cout << frames << ',' << (reject ? "late-reject" : "durable") << ',' << sample << ','
                          << std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count() << '\n';
            }
        }
        if (reject) {
            archived.back().back() ^= std::byte{1};
        }
    }
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: inspection-probe DATA_DIRECTORY FRAMES SAMPLES");
    const auto frames = std::stoul(argv[2]);
    const auto samples = std::stoul(argv[3]);
    require(frames >= 4 && frames <= 1025 && samples >= 1 && samples <= 9, "probe bounds exceeded");
    measure(argv[1], static_cast<unsigned>(frames), static_cast<unsigned>(samples));
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
