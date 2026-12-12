#define main glifistore_storage_tests_main
#include "fixture.hpp"
#undef main

namespace {

constexpr std::array frame_counts{2U, 257U, 1025U};
constexpr std::byte kPayloadValue{0x45};

std::filesystem::path named(const std::filesystem::path& directory, unsigned frames, std::string_view type) {
    return directory / (std::to_string(frames) + "-" + std::string(type) + ".wal");
}

std::vector<std::byte> target(unsigned frames) {
    std::vector<std::byte> payload((frames - 1) * kPageBytes + 33, kPayloadValue);
    for (unsigned ordinal = 0; ordinal < frames; ++ordinal) {
        payload[ordinal * kPageBytes] = static_cast<std::byte>(ordinal % 251);
    }
    return payload;
}

void setup(const std::filesystem::path& directory) {
    const auto seed = directory / "seed.gsdb";
    take(SnapshotFile::open(seed)).reset();
    const auto root = read_file(seed);
    for (const auto frames : frame_counts) {
        auto archive = make_wal(root, 1, target(frames));
        write_file(named(directory, frames, "complete"), archive);
        archive[kWalHeaderBytes + (frames - 1) * kFrameBytes + 16] ^= std::byte{1};
        write_file(named(directory, frames, "invalid"), archive);
    }
}

void run(const std::filesystem::path& directory, std::string_view arm, std::string_view batch) {
    const auto seed = directory / "seed.gsdb";
    const auto trial = directory / "trial.gsdb";
    const auto trial_wal = wal_path(trial);
    const auto reset = [&](unsigned frames, std::string_view type) {
        require(std::filesystem::copy_file(seed, trial, std::filesystem::copy_options::overwrite_existing),
                "restore exact seed main");
        require(std::filesystem::copy_file(named(directory, frames, type), trial_wal,
                                           std::filesystem::copy_options::overwrite_existing),
                "restore exact seed WAL");
    };
    for (const auto frames : frame_counts) {
        const auto expected = target(frames);
        const auto measure = [&](std::string_view type, int sample) {
            const auto start = std::chrono::steady_clock::now();
            auto reopened = SnapshotFile::open(trial);
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - start);
            if (type == "complete") {
                const auto snapshot = take(take(std::move(reopened))->read());
                require(snapshot.generation == 1 && snapshot.payload == expected &&
                            std::filesystem::file_size(trial_wal) == 0,
                        "complete replay must commit the same generation, payload and empty WAL");
            } else {
                require(!reopened && reopened.error().code == ErrorCode::corruption &&
                            reopened.error().message == "invalid or unordered WAL page frame" &&
                            std::filesystem::file_size(trial_wal) ==
                                std::filesystem::file_size(named(directory, frames, type)) &&
                            read_file(trial) == read_file(seed),
                        "invalid final frame must preserve the main file and leave full WAL extent");
            }
            if (sample >= 0) {
                std::cout << arm << ',' << batch << ',' << frames << ',' << type << ',' << sample << ','
                          << elapsed.count() << '\n';
            }
        };

        reset(frames, "invalid");
        for (int sample = -1; sample < 12; ++sample) {
            measure("invalid", sample);
        }
        for (int sample = -1; sample < 4; ++sample) {
            reset(frames, "complete");
            measure("complete", sample);
        }
    }
}

} // namespace

int main(int argc, char** argv) try {
    require(argc >= 3, "usage: probe setup DIR | probe run DIR ARM BATCH");
    if (std::string_view{argv[1]} == "setup") {
        require(argc == 3, "usage: probe setup DIR");
        setup(argv[2]);
    } else {
        require(argc == 5 && std::string_view{argv[1]} == "run", "usage: probe run DIR ARM BATCH");
        run(argv[2], argv[3], argv[4]);
    }
    return 0;
} catch (const std::exception& exception) {

    std::cerr << exception.what() << '\n';
    return 1;
}
