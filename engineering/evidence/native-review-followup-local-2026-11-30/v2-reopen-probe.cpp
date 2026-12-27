#include "glifistore/storage/snapshot_file.hpp"
#include "vfs/fault_hook.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::storage::SnapshotFile;
namespace fault = glifistore::vfs::detail::testing;

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void check(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::filesystem::path sidecar(std::filesystem::path path) {
    path += ".wal";
    return path;
}

struct StopBeforeInstall {
    const std::filesystem::path& wal;
    bool observed = false;

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& stop = *static_cast<StopBeforeInstall*>(context);
        if (event.path == stop.wal && event.operation == fault::Operation::sync &&
            event.boundary == fault::Boundary::after) {
            stop.observed = true;
            return {fault::Effect::fail_io, 0};
        }
        return {};
    }
};

void measure(const std::filesystem::path& directory, std::size_t bytes) {
    const auto seed = directory / "before-install";
    const auto seed_wal = sidecar(seed);
    const auto sample = directory / "reopen";
    const auto sample_wal = sidecar(sample);
    auto file = take(SnapshotFile::open(seed));
    std::vector<std::byte> target(bytes, std::byte{0x25});
    check(file->commit(target, 1));
    target[1] ^= std::byte{0x20};
    target[bytes / 2] ^= std::byte{0x40};
    StopBeforeInstall stop{seed_wal};
    fault::Observer observer{&stop, StopBeforeInstall::observe};
    const auto interrupted = [&] {
        const fault::ObserverScope scope(observer);
        return file->commit(target, 2);
    }();
    if (!stop.observed || interrupted || interrupted.error().code != glifistore::ErrorCode::indeterminate) {
        throw std::runtime_error("fixture requires the complete redo written before main installation");
    }
    file.reset();

    for (unsigned trial = 0; trial < 3; ++trial) {
        std::filesystem::copy_file(seed, sample, std::filesystem::copy_options::overwrite_existing);
        std::filesystem::copy_file(seed_wal, sample_wal, std::filesystem::copy_options::overwrite_existing);
        const auto start = Clock::now();
        auto reopened = take(SnapshotFile::open(sample));
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
        const auto actual = take(reopened->read());
        if (actual.generation != 2 || actual.payload != target ||
            std::filesystem::file_size(sample_wal) != 0) {
            throw std::runtime_error("reopen differs from the exact target");
        }
        if (trial != 0) {
            std::cout << bytes << ',' << trial << ',' << elapsed.count() << '\n';
        }
    }
    std::filesystem::remove(seed);
    std::filesystem::remove(seed_wal);
    std::filesystem::remove(sample);
    std::filesystem::remove(sample_wal);
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) {
            throw std::runtime_error("supply a private empty scratch directory");
        }
        std::cout << "bytes,sample,elapsed_ns\n";
        measure(argv[1], 4 * 1024 * 1024 + 9);
        measure(argv[1], 16 * 1024 * 1024 + 9);
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
