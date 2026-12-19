// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the exact stock scale fixture, SQL, oracle, and transaction operations.
#include "stock-fixture.inc"

#include <CommonCrypto/CommonDigest.h>
#include <fstream>

namespace {

std::string hash_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    require(input.good(), "cannot read the committed file for its fingerprint");
    CC_SHA256_CTX hash;
    require(CC_SHA256_Init(&hash) == 1, "cannot initialize SHA-256");
    std::array<char, 64 * 1024> scratch;
    while (input.read(scratch.data(), static_cast<std::streamsize>(scratch.size())) || input.gcount() != 0) {
        require(CC_SHA256_Update(&hash, scratch.data(), static_cast<CC_LONG>(input.gcount())) == 1,
                "cannot update SHA-256");
    }
    require(input.eof() && !input.bad(), "committed file fingerprint read failed");
    std::array<unsigned char, CC_SHA256_DIGEST_LENGTH> bytes;
    require(CC_SHA256_Final(bytes.data(), &hash) == 1, "cannot finalize SHA-256");
    constexpr std::string_view hex = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2);
    for (const auto value : bytes) {
        result.push_back(hex[value >> 4U]);
        result.push_back(hex[value & 15U]);
    }
    return result;
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 5, "usage: admission-boundary FILE ENGINE ROWS COLUMNS");
    const std::string_view engine{argv[2]};
    require(engine == "delta" || engine == "consolidated", "unknown fixture engine");
    const auto rows = number(argv[3], 256, 512);
    const auto columns = number(argv[4], 3, 30);
    require((rows == 256 || rows == 512) && (columns == 3 || columns == 30),
            "unknown admission-boundary shape");
    constexpr std::size_t wide_page = 4;
    static_assert(kWorkloads[wide_page] == "wide_page");
    const auto selected = rows / 4;
    const auto lower = rows / 2 + 1 - selected / 2;
    const auto upper = lower + selected;
    const Options scenario{engine, "durable", "single", rows, columns, argv[1]};
    const std::filesystem::path database{argv[1]};
    const auto wal = std::filesystem::path{database.string() + ".wal"};
    require(!std::filesystem::exists(database), "admission control needs a fresh fixture");
    std::vector<Native> owners;
    owners.reserve(1);
    auto& owner = owners.emplace_back(
        take(Native::open(scenario.prefix, scenario.paged_consolidation, scenario.one_worker)));
    take(owner.execute(schema(columns)));
    take(begin(owner));
    std::int64_t accepted = 0;
    require(!load(owner, 1, rows, columns, rows, accepted) && accepted == rows, "fixture load differs");
    const auto commit_started = Clock::now();
    take(commit(owner));
    const auto commit_ns = elapsed(commit_started);
    std::int64_t consolidation_ns = 0;
    if (engine == "consolidated") {
        const auto started = Clock::now();
        take(owner.consolidate());
        consolidation_ns = elapsed(started);
    }

    auto data = fixture(scenario, rows);
    data.page_start = lower;
    data.page_end = upper;
    auto& expected = data.expected[wide_page];
    expected.clear();
    for (auto id = lower; id < upper; ++id) {
        append_row(expected, id, columns);
    }
    require(size_if_present(wal.string()) == 0, "fixture WAL remains live");
    const auto file_bytes = size_if_present(database.string());
    // Fingerprints are outside the query interval. This is the first SQL read on the live owner.
    const auto main_digest = hash_file(database);
    const auto wal_digest = hash_file(wal);
    const auto started = Clock::now();
    const auto live = read_workload(std::span(owners), data, wide_page);
    const auto live_ns = elapsed(started);
    const auto memory = take(glifistore::platform::benchmark_resident_memory());
    require(live == expected, "first selected interval differs from exact stock cells and order");
    require(size_if_present(database.string()) == file_bytes && size_if_present(wal.string()) == 0 &&
                hash_file(database) == main_digest && hash_file(wal) == wal_digest,
            "first range changed committed file bytes");

    std::cout << "{\"oracle\":\"stock_admission_boundary_cells_order_file_bytes_exact\",\"engine\":\""
              << engine << "\",\"source_rows\":" << rows << ",\"columns\":" << columns
              << ",\"lower\":" << lower << ",\"upper\":" << upper
              << ",\"selected_rows\":" << live.size() / static_cast<std::size_t>(columns) << ",\"digest\":\""
              << std::hex << digest(live) << std::dec << "\",\"live_ns\":" << live_ns
              << ",\"commit_ns\":" << commit_ns << ",\"consolidation_ns\":" << consolidation_ns
              << ",\"rss_bytes\":" << memory.current_bytes << ",\"peak_rss_bytes\":" << memory.peak_bytes
              << ",\"main_bytes\":" << file_bytes << ",\"main_sha256\":\"" << main_digest
              << "\",\"wal_sha256\":\"" << wal_digest << "\"}\n";
    return std::cout ? 0 : 1;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
