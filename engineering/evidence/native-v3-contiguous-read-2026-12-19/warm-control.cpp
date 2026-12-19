// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the stock scale fixture and exact SQL operations.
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

struct Sample {
    std::int64_t ns;
    std::size_t rows;
    std::uint64_t hash;
};

std::vector<Sample> measure(std::span<Native> owners, const QueryFixture& data, std::size_t workload,
                            std::size_t calls) {
    const auto columns = static_cast<std::size_t>(data.columns);
    const std::array widths{std::size_t{1}, std::size_t{1}, std::size_t{2}, columns};
    std::vector<Sample> samples;
    samples.reserve(calls);
    for (std::size_t call = 0; call < calls; ++call) {
        const auto started = Clock::now();
        const auto values = read_workload(owners, data, workload);
        const auto ns = elapsed(started);
        require(values == data.expected[workload], "warm query differs from exact stock cells and order");
        samples.push_back({ns, values.size() / widths[workload], digest(values)});
    }
    return samples;
}

void emit_samples(std::span<const Sample> samples) {
    std::cout << '[';
    bool first = true;
    for (const auto& sample : samples) {
        if (!first) {
            std::cout << ',';
        }
        first = false;
        std::cout << "{\"ns\":" << sample.ns << ",\"rows\":" << sample.rows << ",\"digest\":\"" << std::hex
                  << sample.hash << std::dec << "\"}";
    }
    std::cout << ']';
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 5, "usage: warm-control FILE ENGINE MODE COLUMNS");
    const std::string_view engine{argv[2]};
    const std::string_view mode{argv[3]};
    require(engine == "delta" || engine == "consolidated", "unknown fixture engine");
    require(mode == "stock" || mode == "point_first", "unknown warm control mode");
    constexpr std::int64_t rows = 10'000;
    const std::string_view width{argv[4]};
    require(width == "3" || width == "30", "unknown fixture width");
    const std::int64_t columns = width == "3" ? 3 : 30;
    constexpr std::size_t stock_calls = 6;
    constexpr std::size_t extra_calls = 31;
    static_assert(kCountWorkload == 0 && kPointWorkload == 3);
    const Options scenario{engine, "durable", "single", rows, columns, argv[1]};
    const std::filesystem::path database{argv[1]};
    const auto wal = std::filesystem::path{database.string() + ".wal"};
    require(!std::filesystem::exists(database), "warm control needs a fresh fixture");
    std::vector<Native> owners;
    owners.reserve(1);
    auto& owner = owners.emplace_back(
        take(Native::open(scenario.prefix, scenario.paged_consolidation, scenario.one_worker)));
    take(owner.execute(schema(columns)));
    take(begin(owner));
    std::int64_t accepted = 0;
    require(!load(owner, 1, rows, columns, rows, accepted) && accepted == rows, "fixture load differs");
    take(commit(owner));
    if (engine == "consolidated") {
        take(owner.consolidate());
    }
    const auto data = fixture(scenario, rows);
    require(size_if_present(wal.string()) == 0, "fixture WAL remains live");
    const auto file_bytes = size_if_present(database.string());
    const auto main_digest = hash_file(database);
    const auto wal_digest = hash_file(wal);

    std::array<std::vector<Sample>, kPointWorkload + 1> stock;
    std::vector<Sample> extra_point;
    std::vector<Sample> extra_count;
    if (mode == "stock") {
        // Preserve the stock prefix COUNT, SUM, GROUP, POINT, each first plus five repeats.
        for (std::size_t workload = 0; workload <= kPointWorkload; ++workload) {
            stock[workload] = measure(owners, data, workload, stock_calls);
        }
        extra_point = measure(owners, data, kPointWorkload, extra_calls);
        extra_count = measure(owners, data, kCountWorkload, extra_calls);
    } else {
        // The point is the first SQL read on this canonical live owner.
        stock[kPointWorkload] = measure(owners, data, kPointWorkload, stock_calls);
        extra_point = measure(owners, data, kPointWorkload, extra_calls);
        stock[kCountWorkload] = measure(owners, data, kCountWorkload, stock_calls);
        extra_count = measure(owners, data, kCountWorkload, extra_calls);
    }
    const auto memory = take(glifistore::platform::benchmark_resident_memory());
    require(size_if_present(database.string()) == file_bytes && hash_file(database) == main_digest &&
                hash_file(wal) == wal_digest,
            "warm reads changed committed file bytes");
    std::cout << "{\"oracle\":\"all_warm_cells_order_and_file_bytes_exact\",\"engine\":\"" << engine
              << "\",\"mode\":\"" << mode << "\",\"rows\":" << rows << ",\"columns\":" << columns
              << ",\"stock\":{";
    bool first = true;
    for (std::size_t workload = 0; workload < stock.size(); ++workload) {
        if (!stock[workload].empty()) {
            if (!first) {
                std::cout << ',';
            }
            first = false;
            emit_text(kWorkloads[workload]);
            std::cout << ':';
            emit_samples(stock[workload]);
        }
    }
    std::cout << "},\"steady\":{\"point\":";
    emit_samples(extra_point);
    std::cout << ",\"count\":";
    emit_samples(extra_count);
    std::cout << "},\"rss_bytes\":" << memory.current_bytes << ",\"peak_rss_bytes\":" << memory.peak_bytes
              << ",\"main_bytes\":" << file_bytes << ",\"main_sha256\":\"" << main_digest
              << "\",\"wal_sha256\":\"" << wal_digest << "\"}\n";
    return std::cout ? 0 : 1;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
