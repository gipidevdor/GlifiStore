#define main glifistore_v3_storage_tests_main
#include "fixture.hpp"
#undef main

#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

namespace {

constexpr std::size_t kGroupFrames = 4;
enum class Failure { idle, bulk, bulk_and_late_frame, short_batch, interrupted_partial };

struct Observation {
    bool active = false;
    bool footer_seen = false;
    int wal_fd = -1;
    std::size_t frames = 0;
    Failure failure = Failure::idle;
    std::size_t reads = 0;
    std::size_t frame_requests = 0;
    std::size_t inspection_bytes = 0;
    std::size_t bulk = 0;
    std::size_t singles = 0;
    std::size_t later_wal = 0;
    std::size_t partial_steps = 0;
    std::array<std::size_t, 9> ordinals{};
    std::array<char, 24> mutations{};
    std::size_t mutation_count = 0;

    void record(char event) {
        if (mutation_count == mutations.size()) {
            std::abort();
        }
        mutations[mutation_count++] = event;
    }

    std::string_view sequence() const {
        return {mutations.data(), mutation_count};
    }
};

Observation observation;

struct Archive {
    RecoveryFixture fixture;
    TestRoot target;
    std::vector<std::byte> base;
    std::vector<std::byte> expected;
    std::vector<std::byte> wal;

    explicit Archive(std::size_t count)
        : target{2, fixture.base.high_water + count, fixture.base.high_water + count},
          base(fixture.base_main()) {
        auto pages = std::vector<TestImage>(count);
        for (std::size_t ordinal = 0; ordinal + 1 < count; ++ordinal) {
            pages[ordinal] = page(fixture.identity, 7, fixture.base.high_water + ordinal + 1, 2,
                                  std::array{std::byte{0x42}});
        }
        pages.back() = root_set(fixture.identity, target, 2, 1);
        wal = redo(fixture.identity, fixture.base, target, pages);
        pages.insert(pages.begin(), fixture.original.begin(), fixture.original.end());
        expected = checkpoint(fixture.identity, target, pages);
    }
};

void inspect_complete(const Scratch& scratch, std::size_t count, bool baseline, Failure failure) {
    const Archive archive{count};
    const auto path = scratch.path("inspection-transfer");
    write_file(path, archive.base);
    write_file(wal_path(path), archive.wal);
    observation = Observation{.active = true, .frames = count, .failure = failure};
    auto ready = take(v3::File::open(path));
    const auto observed = std::exchange(observation, {});
    require(take(ready->anchor()) == wire_anchor(archive.fixture, archive.target) &&
                take(ready->root_set()).catalog == v3::PageRef{2, 1},
            "complete replay publishes its exact target");
    ready.reset();
    expect_pair(path, archive.expected, {});

    const auto grouped = (count + kGroupFrames - 1) / kGroupFrames;
    const auto expected_requests = baseline ? count : grouped;
    const bool partial = failure == Failure::interrupted_partial;
    require(observed.frame_requests == expected_requests + (partial ? 1 : 0) &&
                observed.inspection_bytes == count * kFrameBytes + (partial ? kGroupFrames * kFrameBytes : 0),
            "inspection read grouping and requested byte budget match");
    require(observed.later_wal == count + 1 && observed.footer_seen,
            "overlay and per-page apply reads remain in place");
    require(observed.reads == expected_requests + count + 8 + (partial ? 2 : 0),
            "native pread request count matches the complete open budget");
    std::string sequence = "WD";
    sequence.append(count, 'P');
    sequence += "AMAMTW";
    require(observed.sequence() == sequence, "four full fences, directory fence and write ordering match");
    if (partial) {
        require(observed.partial_steps == 2, "interrupted/partial transfer advanced to the final segment");
        std::cout << "candidate EINTR and positive partial transfer resume with the same exact target\n";
    } else {
        std::cout << (baseline ? "baseline" : "candidate") << ',' << count << ','
                  << observed.frame_requests + 2 << ','
                  << observed.inspection_bytes + kWalHeaderBytes + kFooterBytes << ',' << observed.reads
                  << ',' << observed.later_wal << ',' << observed.sequence() << '\n';
    }
}

void inspect_failures(const Scratch& scratch) {
    constexpr std::size_t count = kGroupFrames + 1;
    const Archive archive{count};
    const auto path = scratch.path("inspection-read-failure");
    write_file(path, archive.base);
    const auto check = [&](Failure fail, const std::vector<std::byte>& wal, ErrorCode expected,
                           std::initializer_list<std::size_t> single_ordinals) {
        write_file(wal_path(path), wal);
        observation = Observation{.active = true, .frames = count, .failure = fail};
        const auto opened = v3::File::open(path);
        const auto observed = std::exchange(observation, {});
        require(!opened && opened.error().code == expected, "expected inspection error");
        require(observed.bulk == 1 && observed.singles == single_ordinals.size() &&
                    std::ranges::equal(std::span(observed.ordinals).first(observed.singles), single_ordinals),
                "failure read order and bound match");
        require(!observed.footer_seen && observed.sequence().empty(), "inspection failures precede mutation");
        expect_pair(path, archive.base, wal);
    };

    auto damaged = archive.wal;
    damaged[kWalHeaderBytes + 16] ^= std::byte{1};
    check(Failure::bulk_and_late_frame, damaged, ErrorCode::corruption, {0});
    check(Failure::bulk_and_late_frame, archive.wal, ErrorCode::io, {0, 1, 2});
    check(Failure::bulk, archive.wal, ErrorCode::io, {0, 1, 2, 3});
    check(Failure::short_batch, archive.wal, ErrorCode::io, {4});
    std::cout << "candidate four bounded read failures preserve the exact main/WAL pair\n";
    inspect_complete(scratch, count, false, Failure::interrupted_partial);
}

} // namespace

extern "C" ssize_t glifistore_observed_pread(int fd, void* buffer, std::size_t count, off_t offset) {
    if (!observation.active) {
        return ::pread(fd, buffer, count, offset);
    }
    ++observation.reads;
    if (offset == 0 && count == kWalHeaderBytes) {
        observation.wal_fd = fd;
    } else if (fd == observation.wal_fd && observation.footer_seen) {
        ++observation.later_wal;
    } else if (fd == observation.wal_fd &&
               offset == static_cast<off_t>(kWalHeaderBytes + observation.frames * kFrameBytes) &&
               count == kFooterBytes) {
        observation.footer_seen = true;
    } else if (fd == observation.wal_fd && offset >= static_cast<off_t>(kWalHeaderBytes)) {
        const auto start = static_cast<std::size_t>(offset) - kWalHeaderBytes;
        if (start % kFrameBytes == 0) {
            ++observation.frame_requests;
            observation.inspection_bytes += count;
            const auto ordinal = start / kFrameBytes;
            if (count == kGroupFrames * kFrameBytes) {
                ++observation.bulk;
                if (observation.failure == Failure::bulk ||
                    observation.failure == Failure::bulk_and_late_frame) {
                    errno = EIO;
                    return -1;
                }
                if (observation.failure == Failure::interrupted_partial) {
                    if (observation.partial_steps++ == 0) {
                        errno = EINTR;
                        return -1;
                    }
                    return ::pread(fd, buffer, count - 33, offset);
                }
            } else if (count == kFrameBytes) {
                if (observation.singles == observation.ordinals.size()) {
                    std::abort();
                }
                observation.ordinals[observation.singles++] = ordinal;
                if ((observation.failure == Failure::bulk_and_late_frame && ordinal == 2) ||
                    (observation.failure == Failure::short_batch && ordinal == observation.frames - 1)) {
                    errno = EIO;
                    return -1;
                }
            }
        }
    }
    return ::pread(fd, buffer, count, offset);
}

extern "C" ssize_t glifistore_observed_pwrite(int fd, const void* buffer, std::size_t count, off_t offset) {
    if (observation.active) {
        observation.record(offset < static_cast<off_t>(kDataStart) ? 'A' : 'P');
    }
    return ::pwrite(fd, buffer, count, offset);
}

extern "C" int glifistore_observed_fcntl(int fd, int command, ...) {
    if (command != F_FULLFSYNC) {
        std::abort();
    }
    if (observation.active) {
        observation.record(fd == observation.wal_fd ? 'W' : 'M');
    }
    return ::fcntl(fd, command);
}

extern "C" int glifistore_observed_fsync(int fd) {
    if (observation.active) {
        observation.record('D');
    }
    return ::fsync(fd);
}

extern "C" int glifistore_observed_ftruncate(int fd, off_t length) {
    if (observation.active) {
        if (fd != observation.wal_fd || length != 0) {
            std::abort();
        }
        observation.record('T');
    }
    return ::ftruncate(fd, length);
}

int main(int argc, char** argv) try {
    require(argc == 2, "usage: inspection-io-probe baseline|candidate");
    const auto mode = std::string_view{argv[1]};
    require(mode == "baseline" || mode == "candidate", "unknown inspection implementation");
    const bool baseline = mode == "baseline";
    const Scratch scratch;
    std::cout
        << "variant,frames,inspection_preads,inspection_bytes,total_preads,later_wal_preads,mutation_order\n";
    for (const std::size_t frames : {1U, 5U, 9U}) {
        inspect_complete(scratch, frames, baseline, Failure::idle);
    }
    if (!baseline) {
        inspect_failures(scratch);
    }
    return 0;
} catch (const std::exception& exception) {

    std::cerr << exception.what() << '\n';
    return 1;
}
