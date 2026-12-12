#define main glifistore_storage_tests_main
#include "fixture.hpp"
#undef main

namespace {

constexpr std::size_t payload_bytes = 16 * 1024 * 1024 - 31;
constexpr std::array frame_ordinals{std::size_t{341}, std::size_t{682}};
constexpr std::byte original_value{0x45};
constexpr std::byte updated_value{0x46};

void create_fixture(const std::filesystem::path& directory) {
    const auto seed = directory / "seed.gsdb";
    auto database = take(SnapshotFile::open(seed));
    std::vector<std::byte> target(payload_bytes, original_value);
    success(database->commit(target, 1));
    database.reset();

    std::array<std::byte, 64> root{};
    std::ifstream stream(seed, std::ios::binary);
    stream.read(reinterpret_cast<char*>(root.data()), static_cast<std::streamsize>(root.size()));
    require(stream.good(), "read complete fixture root descriptor");
    for (const auto ordinal : frame_ordinals) {
        target[ordinal * kPageBytes] = updated_value;
    }
    auto wal = select_frames(make_wal(root, 2, target), {frame_ordinals[0], frame_ordinals[1]});
    write_file(directory / "complete.wal", wal);
    store(wal, 52, load(wal, 52, 4) ^ 1U, 4);
    reseal_wal(wal);
    write_file(directory / "bad-target-crc.wal", wal);
}

void replay(const std::filesystem::path& directory, std::string_view arm, std::string_view batch) {
    const auto trial = directory / "trial.gsdb";
    const auto complete = read_file(directory / "complete.wal");
    const auto bad_target = read_file(directory / "bad-target-crc.wal");
    const auto reset = [&](std::span<const std::byte> wal) {
        require(std::filesystem::copy_file(directory / "seed.gsdb", trial,
                                          std::filesystem::copy_options::overwrite_existing),
                "reset exact seed file before timing");
        write_file(wal_path(trial), wal);
    };
    const auto measure = [&](std::string_view scenario, int sample, bool success_expected) {
        const auto start = std::chrono::steady_clock::now();
        auto owner = SnapshotFile::open(trial);
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
        if (success_expected) {
            auto database = take(std::move(owner));
            const auto snapshot = take(database->layout());
            require(snapshot.generation == 2 && snapshot.payload_bytes == payload_bytes,
                    "successful replay generation and extent");
            std::array<std::byte, kPageBytes> page{};
            for (const auto ordinal : frame_ordinals) {
                success(database->read_page(ordinal, 2, page));
                require(page.front() == updated_value && page.back() == original_value,
                        "successful replay applies each selected frame");
            }
            success(database->read_page(payload_bytes / kPageBytes, 2, page));
            require(page.front() == original_value && page.back() == std::byte{},
                    "successful replay preserves the partial tail and canonical padding");
            database.reset();
            require(std::filesystem::file_size(wal_path(trial)) == 0, "successful replay retires WAL");
        } else {
            require(!owner && owner.error().code == ErrorCode::corruption &&
                        owner.error().message == "reconstructed WAL payload checksum mismatch" &&
                        read_file(wal_path(trial)) == bad_target,
                    "reconstruction failure follows all gap reads and preserves WAL");
        }
        if (sample >= 0) {
            std::cout << arm << ',' << batch << ',' << scenario << ',' << sample << ',' << elapsed.count()
                      << '\n';
        }
    };

    reset(bad_target);
    measure("reconstruction_reject", -1, false);
    for (int sample = 0; sample != 8; ++sample) {
        measure("reconstruction_reject", sample, false);
    }
    for (int sample = -1; sample != 3; ++sample) {
        reset(complete);
        measure("durable_replay", sample, true);
    }
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 3 || argc == 5, "usage: probe setup DIR | probe run DIR ARM BATCH");
    if (std::string_view{argv[1]} == "setup") {
        require(argc == 3, "usage: probe setup DIR");
        create_fixture(argv[2]);
    } else {
        require(argc == 5 && std::string_view{argv[1]} == "run", "usage: probe run DIR ARM BATCH");
        replay(argv[2], argv[3], argv[4]);
    }
    return 0;
} catch (const std::exception& exception) {
    std::cerr << exception.what() << '\n';
    return 1;
}
