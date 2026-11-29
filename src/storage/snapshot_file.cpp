#include "glifistore/storage/snapshot_file.hpp"

#include "glifistore/core/codec.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <limits>
#include <new>
#include <optional>
#include <random>
#include <string>
#include <utility>

namespace glifistore::storage {
namespace {

constexpr std::uint64_t kPageBytes = 16 * 1024;
constexpr std::uint64_t kDataOffset = 2 * kPageBytes;
constexpr std::uint64_t kMaxPayloadBytes = 64 * 1024 * 1024;
constexpr std::uint64_t kMaxFileBytes = 1024 * 1024 * 1024;
constexpr std::size_t kWalHeaderBytes = 64;
constexpr std::size_t kWalFooterBytes = 32;
constexpr std::array<char, 8> kMainMagic = {'G', 'L', 'I', 'F', 'R', '0', '0', '1'};
constexpr std::array<char, 8> kWalMagic = {'G', 'L', 'I', 'F', 'W', '0', '0', '1'};
constexpr std::array<char, 8> kCommitMagic = {'G', 'L', 'I', 'F', 'C', '0', '0', '1'};

Error error(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

using core::crc32c;

void put_u64(std::span<std::byte> bytes, std::size_t offset, std::uint64_t value, std::size_t width = 8) {
    for (std::size_t index = 0; index != width; ++index) {
        bytes[offset + index] = static_cast<std::byte>((value >> (index * 8)) & 0xffU);
    }
}

std::uint64_t get_u64(std::span<const std::byte> bytes, std::size_t offset, std::size_t width = 8) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index != width; ++index) {
        value |= std::uint64_t{std::to_integer<std::uint8_t>(bytes[offset + index])} << (index * 8);
    }
    return value;
}

void put_magic(std::span<std::byte> bytes, const std::array<char, 8>& magic) {
    for (std::size_t index = 0; index != magic.size(); ++index) {
        bytes[index] = static_cast<std::byte>(magic[index]);
    }
}

bool has_magic(std::span<const std::byte> bytes, const std::array<char, 8>& magic) {
    for (std::size_t index = 0; index != magic.size(); ++index) {
        if (bytes[index] != static_cast<std::byte>(magic[index])) {
            return false;
        }
    }
    return true;
}

bool checksum_valid(std::span<const std::byte> bytes, std::size_t checksum_offset) {
    std::uint32_t crc = 0xffffffffU;
    for (std::size_t index = 0; index != bytes.size(); ++index) {
        const auto byte = index >= checksum_offset && index < checksum_offset + 4
                              ? std::uint8_t{0}
                              : std::to_integer<std::uint8_t>(bytes[index]);
        crc ^= byte;
        for (unsigned bit = 0; bit != 8; ++bit) {
            crc = (crc >> 1U) ^ (0x82f63b78U & (0U - (crc & 1U)));
        }
    }
    return get_u64(bytes, checksum_offset, 4) == static_cast<std::uint32_t>(~crc);
}

using vfs::detail::NativeFile;
using vfs::detail::sync_parent;

struct Header {
    std::uint64_t generation = 0;
    std::uint64_t offset = 0;
    std::uint64_t length = 0;
    std::uint32_t payload_crc = 0;
    std::uint64_t identity_low = 0;
    std::uint64_t identity_high = 0;
};

std::array<std::byte, kPageBytes> encode_header(const Header& header) {
    std::array<std::byte, kPageBytes> bytes{};
    put_magic(bytes, kMainMagic);
    put_u64(bytes, 8, 1, 4);
    put_u64(bytes, 12, kPageBytes, 4);
    put_u64(bytes, 16, header.generation);
    put_u64(bytes, 24, header.offset);
    put_u64(bytes, 32, header.length);
    put_u64(bytes, 40, header.payload_crc, 4);
    put_u64(bytes, 48, header.identity_low);
    put_u64(bytes, 56, header.identity_high);
    put_u64(bytes, 44, crc32c(bytes), 4);
    return bytes;
}

std::optional<Header> decode_header(std::span<const std::byte> bytes) {
    if (!has_magic(bytes, kMainMagic) || get_u64(bytes, 8, 4) != 1 || get_u64(bytes, 12, 4) != kPageBytes ||
        !checksum_valid(bytes, 44) ||
        !std::all_of(bytes.begin() + 64, bytes.end(), [](std::byte byte) { return byte == std::byte{}; })) {
        return std::nullopt;
    }
    Header header{get_u64(bytes, 16), get_u64(bytes, 24),
                  get_u64(bytes, 32), static_cast<std::uint32_t>(get_u64(bytes, 40, 4)),
                  get_u64(bytes, 48), get_u64(bytes, 56)};
    if (header.length > kMaxPayloadBytes || (header.identity_low == 0 && header.identity_high == 0)) {
        return std::nullopt;
    }
    if (header.generation == 0) {
        if (header.offset != 0 || header.length != 0 || header.payload_crc != 0) {
            return std::nullopt;
        }
    } else if (header.offset < kDataOffset || header.offset % kPageBytes != 0 ||
               header.offset > kMaxFileBytes || header.length > kMaxFileBytes - header.offset) {
        return std::nullopt;
    }
    return header;
}

bool same_identity(const Header& left, const Header& right) {
    return left.identity_low == right.identity_low && left.identity_high == right.identity_high;
}

bool same_snapshot(const Header& left, const Header& right) {
    return same_identity(left, right) && left.generation == right.generation && left.offset == right.offset &&
           left.length == right.length && left.payload_crc == right.payload_crc;
}

} // namespace

struct SnapshotFile::Impl {
    NativeFile main;
    NativeFile wal;
    Header header;
    Snapshot snapshot;
    bool poisoned = false;

    [[nodiscard]] Result<void> clear_wal() {
        if (auto resized = wal.resize(0); !resized) {
            return resized;
        }
        return wal.sync();
    }

    [[nodiscard]] Result<void> publish(std::span<const std::byte> payload, std::uint64_t generation) {
        auto file_bytes = main.size();
        if (!file_bytes) {
            return std::unexpected(file_bytes.error());
        }
        const auto occupied_bytes = std::max(*file_bytes, kDataOffset);
        if (occupied_bytes > kMaxFileBytes - (kPageBytes - 1)) {
            return std::unexpected(
                error(ErrorCode::limit, "snapshot file reached its 1 GiB prototype limit"));
        }
        const auto offset = ((occupied_bytes + kPageBytes - 1) / kPageBytes) * kPageBytes;
        if (payload.size() > kMaxFileBytes - offset) {
            return std::unexpected(
                error(ErrorCode::limit, "snapshot file reached its 1 GiB prototype limit"));
        }
        Header next{generation,          offset, payload.size(), crc32c(payload), header.identity_low,
                    header.identity_high};
        if (auto written = main.write(offset, payload); !written) {
            return written;
        }
        // Empty payloads still need their referenced extent to exist.
        if (payload.empty() && *file_bytes < offset) {
            if (auto resized = main.resize(offset); !resized) {
                return resized;
            }
        }
        if (auto synced = main.sync(); !synced) {
            return synced;
        }
        const auto bytes = encode_header(next);
        const auto first_slot = generation % 2;
        for (const auto slot : {first_slot, std::uint64_t{1} - first_slot}) {
            if (auto written = main.write(slot * kPageBytes, bytes); !written) {
                return written;
            }
            if (auto synced = main.sync(); !synced) {
                return synced;
            }
        }
        header = next;
        return {};
    }

    [[nodiscard]] Result<void> recover() {
        auto wal_bytes = wal.size();
        if (!wal_bytes) {
            return std::unexpected(wal_bytes.error());
        }
        if (*wal_bytes == 0) {
            return {};
        }
        if (*wal_bytes < kWalHeaderBytes) {
            return clear_wal();
        }
        if (*wal_bytes > kMaxPayloadBytes + kWalHeaderBytes + kWalFooterBytes) {
            return std::unexpected(error(ErrorCode::corruption, "WAL exceeds the snapshot format limit"));
        }
        std::array<std::byte, kWalHeaderBytes> wal_header{};
        if (auto read = wal.read(0, wal_header); !read) {
            return read;
        }
        if (!has_magic(wal_header, kWalMagic) || get_u64(wal_header, 8, 4) != 1 ||
            get_u64(wal_header, 12, 4) != 0 || get_u64(wal_header, 56) != 0 ||
            !checksum_valid(wal_header, 36)) {
            return std::unexpected(error(ErrorCode::corruption, "invalid WAL header"));
        }
        const auto generation = get_u64(wal_header, 16);
        const auto length = get_u64(wal_header, 24);
        if (length > kMaxPayloadBytes || get_u64(wal_header, 40) != header.identity_low ||
            get_u64(wal_header, 48) != header.identity_high) {
            return std::unexpected(error(ErrorCode::corruption, "WAL length or database identity mismatch"));
        }
        const auto expected_bytes = kWalHeaderBytes + length + kWalFooterBytes;
        if (*wal_bytes < expected_bytes) {
            return clear_wal();
        }
        if (*wal_bytes != expected_bytes) {
            return std::unexpected(error(ErrorCode::corruption, "unexpected trailing bytes in WAL"));
        }
        std::array<std::byte, kWalFooterBytes> footer{};
        if (auto read = wal.read(kWalHeaderBytes + length, footer); !read) {
            return read;
        }
        if (!has_magic(footer, kCommitMagic) || get_u64(footer, 8) != generation ||
            get_u64(footer, 16) != length || get_u64(footer, 28, 4) != 0 || !checksum_valid(footer, 24)) {
            return std::unexpected(error(ErrorCode::corruption, "invalid complete WAL commit marker"));
        }
        std::vector<std::byte> payload(static_cast<std::size_t>(length));
        if (auto read = wal.read(kWalHeaderBytes, payload); !read) {
            return read;
        }
        const auto payload_crc = static_cast<std::uint32_t>(get_u64(wal_header, 32, 4));
        if (crc32c(payload) != payload_crc) {
            return std::unexpected(error(ErrorCode::corruption, "committed WAL checksum mismatch"));
        }
        if (generation == header.generation) {
            if (payload != snapshot.payload) {
                return std::unexpected(error(ErrorCode::corruption, "WAL disagrees with checkpoint"));
            }
            // Repair the redundant slot before retiring the only remaining recovery record.
            const auto bytes = encode_header(header);
            for (std::uint64_t slot = 0; slot != 2; ++slot) {
                if (auto written = main.write(slot * kPageBytes, bytes); !written) {
                    return written;
                }
            }
            if (auto synced = main.sync(); !synced) {
                return synced;
            }
        } else {
            if (header.generation == std::numeric_limits<std::uint64_t>::max() ||
                generation != header.generation + 1) {
                return std::unexpected(error(ErrorCode::corruption, "WAL generation is not a successor"));
            }
            if (auto published = publish(payload, generation); !published) {
                return published;
            }
            snapshot = Snapshot{generation, std::move(payload)};
        }
        return clear_wal();
    }
};

SnapshotFile::SnapshotFile(ConstructionToken, std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

SnapshotFile::~SnapshotFile() = default;

[[nodiscard]] Result<std::unique_ptr<SnapshotFile>> SnapshotFile::open(const std::filesystem::path& path) {
    try {
        if (path.empty()) {
            return std::unexpected(error(ErrorCode::invalid_argument, "database path is empty"));
        }
        auto impl = std::make_unique<Impl>();
        auto created = impl->main.open(path);
        if (!created) {
            return std::unexpected(created.error());
        }
        if (auto locked = impl->main.lock(); !locked) {
            return std::unexpected(locked.error());
        }
        auto main_bytes = impl->main.size();
        if (!main_bytes) {
            return std::unexpected(main_bytes.error());
        }
        if (*created) {
            std::random_device random;
            impl->header.identity_low = (std::uint64_t{random()} << 32) ^ random();
            impl->header.identity_high = (std::uint64_t{random()} << 32) ^ random();
            if (impl->header.identity_low == 0 && impl->header.identity_high == 0) {
                impl->header.identity_low = 1;
            }
            const auto bytes = encode_header(impl->header);
            for (std::uint64_t slot = 0; slot != 2; ++slot) {
                if (auto written = impl->main.write(slot * kPageBytes, bytes); !written) {
                    return std::unexpected(written.error());
                }
            }
            if (auto synced = impl->main.sync(); !synced) {
                return std::unexpected(synced.error());
            }
            if (auto synced = sync_parent(path); !synced) {
                return std::unexpected(synced.error());
            }
        } else {
            if (*main_bytes < kDataOffset || *main_bytes > kMaxFileBytes) {
                return std::unexpected(error(ErrorCode::corruption, "invalid snapshot file size"));
            }
            std::array<std::byte, kPageBytes> first_bytes{};
            std::array<std::byte, kPageBytes> second_bytes{};
            if (auto read = impl->main.read(0, first_bytes); !read) {
                return std::unexpected(read.error());
            }
            if (auto read = impl->main.read(kPageBytes, second_bytes); !read) {
                return std::unexpected(read.error());
            }
            const auto first = decode_header(first_bytes);
            const auto second = decode_header(second_bytes);
            if (!first && !second) {
                return std::unexpected(
                    error(ErrorCode::corruption, "no valid GlifiStore relational v1 superblock"));
            }
            if (first && second &&
                (!same_identity(*first, *second) ||
                 (first->generation == second->generation && !same_snapshot(*first, *second)))) {
                return std::unexpected(
                    error(ErrorCode::corruption, "superblocks disagree on database identity or root"));
            }
            impl->header = first && (!second || first->generation >= second->generation) ? *first : *second;
            const auto& header = impl->header;
            if (header.generation != 0 &&
                (header.offset > *main_bytes || header.length > *main_bytes - header.offset)) {
                return std::unexpected(error(ErrorCode::corruption, "checkpoint payload is truncated"));
            }
            impl->snapshot.generation = header.generation;
            impl->snapshot.payload.resize(static_cast<std::size_t>(header.length));
            if (auto read = impl->main.read(header.offset, impl->snapshot.payload); !read) {
                return std::unexpected(read.error());
            }
            if (crc32c(impl->snapshot.payload) != header.payload_crc) {
                return std::unexpected(error(ErrorCode::corruption, "checkpoint payload checksum mismatch"));
            }
        }
        auto wal_path = path;
        wal_path += ".wal";
        auto wal_created = impl->wal.open(wal_path);
        if (!wal_created) {
            return std::unexpected(wal_created.error());
        }
        if (*wal_created) {
            if (auto synced = impl->wal.sync(); !synced) {
                return std::unexpected(synced.error());
            }
            if (auto synced = sync_parent(wal_path); !synced) {
                return std::unexpected(synced.error());
            }
        }
        if (auto recovered = impl->recover(); !recovered) {
            return std::unexpected(recovered.error());
        }
        return std::make_unique<SnapshotFile>(ConstructionToken{}, std::move(impl));
    } catch (const std::bad_alloc&) {
        return std::unexpected(error(ErrorCode::limit, "insufficient memory to open snapshot"));
    } catch (const std::exception& exception) {
        return std::unexpected(
            error(ErrorCode::io, std::string{"snapshot open failed: "} + exception.what()));
    }
}

[[nodiscard]] Result<Snapshot> SnapshotFile::read() {
    if (impl_->poisoned) {
        return std::unexpected(
            error(ErrorCode::indeterminate, "snapshot file must be reopened after commit failure"));
    }
    try {
        return impl_->snapshot;
    } catch (const std::bad_alloc&) {
        return std::unexpected(error(ErrorCode::limit, "insufficient memory to read snapshot"));
    }
}

[[nodiscard]] Result<void> SnapshotFile::commit(std::span<const std::byte> payload,
                                                std::uint64_t next_generation) {
    if (impl_->poisoned) {
        return std::unexpected(
            error(ErrorCode::indeterminate, "snapshot file must be reopened after commit failure"));
    }
    if (payload.size() > kMaxPayloadBytes) {
        return std::unexpected(error(ErrorCode::limit, "snapshot payload exceeds 64 MiB"));
    }
    if (impl_->header.generation == std::numeric_limits<std::uint64_t>::max() ||
        next_generation != impl_->header.generation + 1) {
        return std::unexpected(error(ErrorCode::conflict, "snapshot generation is not the next generation"));
    }
    auto file_bytes = impl_->main.size();
    if (!file_bytes) {
        return std::unexpected(file_bytes.error());
    }
    if (*file_bytes > kMaxFileBytes - (kPageBytes - 1) ||
        payload.size() > kMaxFileBytes - ((*file_bytes + kPageBytes - 1) / kPageBytes) * kPageBytes) {
        return std::unexpected(error(ErrorCode::limit, "snapshot file reached its 1 GiB prototype limit"));
    }
    try {
        Snapshot next{next_generation, std::vector<std::byte>{payload.begin(), payload.end()}};
        std::array<std::byte, kWalHeaderBytes> header{};
        put_magic(header, kWalMagic);
        put_u64(header, 8, 1, 4);
        put_u64(header, 16, next_generation);
        put_u64(header, 24, payload.size());
        put_u64(header, 32, crc32c(payload), 4);
        put_u64(header, 40, impl_->header.identity_low);
        put_u64(header, 48, impl_->header.identity_high);
        put_u64(header, 36, crc32c(header), 4);
        std::array<std::byte, kWalFooterBytes> footer{};
        put_magic(footer, kCommitMagic);
        put_u64(footer, 8, next_generation);
        put_u64(footer, 16, payload.size());
        put_u64(footer, 24, crc32c(footer), 4);

        // Once the WAL is touched, an I/O failure cannot be advertised as a rollback.
        impl_->poisoned = true;
        auto attempt = [&]() -> Result<void> {
            if (auto resized = impl_->wal.resize(0); !resized) {
                return resized;
            }
            if (auto written = impl_->wal.write(0, header); !written) {
                return written;
            }
            if (auto written = impl_->wal.write(kWalHeaderBytes, payload); !written) {
                return written;
            }
            if (auto written = impl_->wal.write(kWalHeaderBytes + payload.size(), footer); !written) {
                return written;
            }
            if (auto synced = impl_->wal.sync(); !synced) {
                return synced;
            }
            if (auto published = impl_->publish(payload, next_generation); !published) {
                return published;
            }
            return impl_->clear_wal();
        };
        if (auto committed = attempt(); !committed) {
            return std::unexpected(error(ErrorCode::indeterminate,
                                         "commit outcome requires reopen: " + committed.error().message));
        }
        impl_->snapshot = std::move(next);
        impl_->poisoned = false;
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(error(impl_->poisoned ? ErrorCode::indeterminate : ErrorCode::limit,
                                     "insufficient memory during snapshot commit"));
    }
}

} // namespace glifistore::storage
