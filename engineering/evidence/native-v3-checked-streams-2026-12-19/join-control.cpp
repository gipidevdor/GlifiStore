// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// The runner supplies the exact stock scale translation unit from the baseline,
// with only its entry point renamed, so the SQL, fixture and timed result
// materialization are identical to the scale benchmark.
#include "stock-fixture.inc"

int main(int argc, char** argv) try {
    require(argc == 4, "usage: join-control FILE ENGINE MODE");
    const std::string_view engine{argv[2]};
    const std::string_view mode{argv[3]};
    require(engine == "delta" || engine == "consolidated", "unknown fixture engine");
    require(mode == "alone" || mode == "after_window", "unknown join preparation");
    require(std::filesystem::is_regular_file(argv[1]), "missing seeded main file");
    constexpr std::int64_t rows = 100'000;
    constexpr std::int64_t columns = 30;
    constexpr std::size_t wide_page = 4;
    constexpr std::size_t equi_join = 5;
    static_assert(kWorkloads[wide_page] == "wide_page" && kWorkloads[equi_join] == "equi_join");
    const Options scenario{engine, "durable", "single", rows, columns, argv[1]};
    const auto data = fixture(scenario, rows);
    require(data.page_start <= data.join_start && data.join_end <= data.page_end,
            "the ordered window does not cover the join range");

    const auto open_started = Clock::now();
    std::array<Native, 1> owners{
        take(Native::open(scenario.prefix, scenario.paged_consolidation, scenario.one_worker))};
    const auto open_ns = elapsed(open_started);
    const std::span<Native> owner_span{owners};

    std::int64_t window_ns = 0;
    std::size_t window_rows = 0;
    std::uint64_t window_digest = 0;
    if (mode == "after_window") {
        const auto started = Clock::now();
        const auto result = read_workload(owner_span, data, wide_page);
        window_ns = elapsed(started);
        require(result == data.expected[wide_page], "ordered window differs from stock fixture oracle");
        window_rows = result.size() / static_cast<std::size_t>(columns);
        window_digest = digest(result);
    }

    const auto started = Clock::now();
    const auto result = read_workload(owner_span, data, equi_join);
    const auto join_ns = elapsed(started);
    require(result == data.expected[equi_join], "first derived join differs from stock fixture oracle");
    const auto memory = take(glifistore::platform::benchmark_resident_memory());

    std::cout << "{\"oracle\":\"stock_cells_exact\",\"join_ns\":" << join_ns
              << ",\"join_rows\":" << result.size() / 2 << ",\"join_digest\":\"" << std::hex << digest(result)
              << std::dec << "\",\"open_ns\":" << open_ns << ",\"rss_bytes\":" << memory.current_bytes
              << ",\"peak_rss_bytes\":" << memory.peak_bytes << ",\"mode\":\"" << mode << "\",\"window\":";
    if (mode == "after_window") {
        std::cout << "{\"ns\":" << window_ns << ",\"rows\":" << window_rows << ",\"digest\":\"" << std::hex
                  << window_digest << std::dec << "\"}";
    } else {
        std::cout << "null";
    }
    std::cout << "}\n";
    return std::cout ? 0 : 1;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
