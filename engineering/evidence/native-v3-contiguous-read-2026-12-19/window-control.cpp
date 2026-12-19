// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the stock scale fixture, SQL, oracle, and transaction operations.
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
    require(argc == 3, "usage: window-control FILE ENGINE");
    const std::string_view engine{argv[2]};
    require(engine == "delta" || engine == "consolidated", "unknown fixture engine");
    constexpr std::int64_t rows = 100'000;
    constexpr std::int64_t columns = 30;
    constexpr std::size_t wide_page = 4;
    static_assert(kWorkloads[wide_page] == "wide_page");
    const Options scenario{engine, "durable", "single", rows, columns, argv[1]};
    const std::filesystem::path database{argv[1]};
    const auto wal = std::filesystem::path{database.string() + ".wal"};
    require(!std::filesystem::exists(database), "window control needs a fresh fixture");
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
    const auto data = fixture(scenario, rows);
    require(size_if_present(wal.string()) == 0, "fixture WAL remains live");
    const auto file_bytes = size_if_present(database.string());
    // The fingerprint reads file bytes outside the timed interval, not SQL or cursor state.
    const auto main_digest = hash_file(database);
    const auto wal_digest = hash_file(wal);
    const auto live_started = Clock::now();
    const auto live = read_workload(std::span(owners), data, wide_page);
    const auto live_ns = elapsed(live_started);
    const auto live_memory = take(glifistore::platform::benchmark_resident_memory());
    require(live == data.expected[wide_page], "live first window differs from stock cells and order");
    require(hash_file(database) == main_digest && hash_file(wal) == wal_digest,
            "live read changed committed file bytes");

    const auto live_count_started = Clock::now();
    const auto live_count = read_workload(std::span(owners), data, kCountWorkload);
    const auto live_count_ns = elapsed(live_count_started);
    const auto live_count_memory = take(glifistore::platform::benchmark_resident_memory());
    require(live_count == data.expected[kCountWorkload], "first count on the live owner differs");
    require(hash_file(database) == main_digest && hash_file(wal) == wal_digest,
            "live count changed committed file bytes");

    owners.clear();
    const auto open_started = Clock::now();
    owners.emplace_back(
        take(Native::open(scenario.prefix, scenario.paged_consolidation, scenario.one_worker)));
    const auto open_ns = elapsed(open_started);
    const auto reopen_started = Clock::now();
    const auto reopened = read_workload(std::span(owners), data, wide_page);
    const auto reopen_ns = elapsed(reopen_started);
    const auto reopen_memory = take(glifistore::platform::benchmark_resident_memory());
    require(reopened == live, "first reopened window differs from exact live cells and order");
    require(hash_file(database) == main_digest && hash_file(wal) == wal_digest,
            "first reopened interval changed committed file bytes");

    // Keep the first reopened SQL read and timer unchanged. The next interval has distinct keys.
    auto second_data = data;
    second_data.page_start = rows / 4 + 1;
    second_data.page_end = second_data.page_start + kPageRows;
    require(second_data.page_end <= data.page_start, "reopened intervals overlap");
    auto& second_expected = second_data.expected[wide_page];
    second_expected.clear();
    for (auto id = second_data.page_start; id < second_data.page_end; ++id) {
        append_row(second_expected, id, columns);
    }
    const auto second_started = Clock::now();
    const auto second = read_workload(std::span(owners), second_data, wide_page);
    const auto second_ns = elapsed(second_started);
    const auto second_memory = take(glifistore::platform::benchmark_resident_memory());
    require(second == second_expected, "second reopened interval differs from stock cells and order");
    const auto missing = owners.front().query(kPage, std::array<Value, 1>{data.page_start});
    require(!missing && missing.error().code == ErrorCode::invalid_argument &&
                missing.error().message == "missing SQL parameter",
            "ordinary window binding error differs");
    require(size_if_present(database.string()) == file_bytes && hash_file(database) == main_digest &&
                hash_file(wal) == wal_digest,
            "reopened intervals changed committed file bytes");

    owners.clear();
    const auto count_open_started = Clock::now();
    owners.emplace_back(
        take(Native::open(scenario.prefix, scenario.paged_consolidation, scenario.one_worker)));
    const auto count_open_ns = elapsed(count_open_started);
    const auto cold_count_started = Clock::now();
    const auto cold_count = read_workload(std::span(owners), data, kCountWorkload);
    const auto cold_count_ns = elapsed(cold_count_started);
    const auto cold_count_memory = take(glifistore::platform::benchmark_resident_memory());
    require(cold_count == live_count, "first count on a new reopened owner differs");
    require(size_if_present(database.string()) == file_bytes && hash_file(database) == main_digest &&
                hash_file(wal) == wal_digest,
            "reopened count changed committed file bytes");

    std::cout << "{\"oracle\":\"stock_two_intervals_count_order_error_file_bytes_exact\",\"engine\":\""
              << engine << "\",\"rows\":" << live.size() / static_cast<std::size_t>(columns)
              << ",\"digest\":\"" << std::hex << digest(live) << std::dec << "\",\"live_ns\":" << live_ns
              << ",\"reopen_window_ns\":" << reopen_ns << ",\"reopen_ns\":" << open_ns
              << ",\"second_start\":" << second_data.page_start << ",\"second_end\":" << second_data.page_end
              << ",\"second_rows\":" << second.size() / static_cast<std::size_t>(columns)
              << ",\"second_digest\":\"" << std::hex << digest(second) << std::dec
              << "\",\"reopen_second_window_ns\":" << second_ns
              << ",\"live_count_rows\":" << live_count.size() << ",\"live_count_digest\":\"" << std::hex
              << digest(live_count) << std::dec << "\",\"live_count_ns\":" << live_count_ns
              << ",\"cold_count_rows\":" << cold_count.size() << ",\"cold_count_digest\":\"" << std::hex
              << digest(cold_count) << std::dec << "\",\"cold_count_ns\":" << cold_count_ns
              << ",\"cold_count_open_ns\":" << count_open_ns << ",\"commit_ns\":" << commit_ns
              << ",\"consolidation_ns\":" << consolidation_ns
              << ",\"live_rss_bytes\":" << live_memory.current_bytes
              << ",\"live_peak_rss_bytes\":" << live_memory.peak_bytes
              << ",\"reopen_rss_bytes\":" << reopen_memory.current_bytes
              << ",\"reopen_peak_rss_bytes\":" << reopen_memory.peak_bytes
              << ",\"reopen_second_rss_bytes\":" << second_memory.current_bytes
              << ",\"reopen_second_peak_rss_bytes\":" << second_memory.peak_bytes
              << ",\"live_count_rss_bytes\":" << live_count_memory.current_bytes
              << ",\"live_count_peak_rss_bytes\":" << live_count_memory.peak_bytes
              << ",\"cold_count_rss_bytes\":" << cold_count_memory.current_bytes
              << ",\"cold_count_peak_rss_bytes\":" << cold_count_memory.peak_bytes
              << ",\"main_bytes\":" << file_bytes << ",\"main_sha256\":\"" << main_digest
              << "\",\"wal_sha256\":\"" << wal_digest << "\"}\n";
    return std::cout ? 0 : 1;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
