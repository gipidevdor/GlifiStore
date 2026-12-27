#define main glifistore_storage_tests_main
#include "fixture.hpp"
#undef main

#include <cerrno>
#include <unistd.h>

namespace {

constexpr std::size_t kBatchFrames = 4;
constexpr std::size_t kFrameCount = kBatchFrames + 1;
enum class Failure { idle, bulk, bulk_and_late_frame, short_batch };

struct Injection {
    Failure failure = Failure::idle;
    std::array<std::size_t, kFrameCount> ordinals{};
    std::size_t singles = 0;
    std::size_t bulk = 0;
};

Injection injection;

void check_failure(const Scratch& scratch) {
    const auto path = scratch.path("replay-frame-read-failure");
    take(SnapshotFile::open(path)).reset();
    const auto main = read_file(path);
    const auto payload = std::vector<std::byte>((kFrameCount - 1) * kPageBytes + 33, std::byte{0x42});
    const auto archive = make_wal(main, 1, payload);

    const auto check = [&](Failure fail, const std::vector<std::byte>& wal, ErrorCode expected,
                           std::initializer_list<std::size_t> single_ordinals) {
        write_file(wal_path(path), wal);
        injection = Injection{fail};
        auto recovered = SnapshotFile::open(path);
        const auto observed = std::exchange(injection, {});
        require(!recovered && recovered.error().code == expected, "expected recovery error");
        require(observed.bulk == 1 && observed.singles == single_ordinals.size() &&
                    std::ranges::equal(std::span(observed.ordinals).first(observed.singles), single_ordinals),
                "observe ordered and bounded recovery frame reads");
        require(read_file(path) == main && read_file(wal_path(path)) == wal,
                "failed frame transfer preserves the exact file pair");
    };

    auto damaged = archive;
    damaged[kWalHeaderBytes + 16] ^= std::byte{1};
    check(Failure::bulk_and_late_frame, damaged, ErrorCode::corruption, {0});
    check(Failure::bulk_and_late_frame, archive, ErrorCode::io, {0, 1, 2});
    check(Failure::bulk, archive, ErrorCode::io, {0, 1, 2, 3});
    check(Failure::short_batch, archive, ErrorCode::io, {4});

    const auto healthy = take(SnapshotFile::open(path));
    const auto snapshot = take(healthy->read());
    require(snapshot.generation == 1 && snapshot.payload == payload && read_file(wal_path(path)).empty(),
            "a fresh owner can replay the intact archive");
}

} // namespace

extern "C" ssize_t glifistore_observed_pread(int fd, void* buffer, std::size_t count, off_t offset) {
    if (injection.failure != Failure::idle && offset >= static_cast<off_t>(kWalHeaderBytes)) {
        const auto start = static_cast<std::size_t>(offset) - kWalHeaderBytes;
        if (start % kFrameBytes == 0) {
            const auto ordinal = start / kFrameBytes;
            if (count == kBatchFrames * kFrameBytes) {
                ++injection.bulk;
                if (injection.failure != Failure::short_batch) {
                    errno = EIO;
                    return -1;
                }
            } else if (count == kFrameBytes) {
                if (injection.singles == injection.ordinals.size()) {
                    std::abort();
                }
                injection.ordinals[injection.singles++] = ordinal;
                if ((injection.failure == Failure::bulk_and_late_frame && ordinal == 2) ||
                    (injection.failure == Failure::short_batch && ordinal == kFrameCount - 1)) {
                    errno = EIO;
                    return -1;
                }
            }
        }
    }
    return ::pread(fd, buffer, count, offset);
}

int main() try {
    check_failure(Scratch{});
    std::cout << "four bounded replay read failures and a clean retry passed\n";
    return 0;
} catch (const std::exception& exception) {

    std::cerr << exception.what() << '\n';
    return 1;
}
