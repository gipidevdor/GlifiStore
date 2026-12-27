// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the stock scale fixture, SQL, oracle, and transaction operations.
#include "stock-fixture.inc"

int main(int argc, char** argv) try {
    require(argc == 4, "usage: rollback-control FILE ENGINE MODE");
    const std::string_view engine{argv[2]};
    const std::string_view mode{argv[3]};
    require(engine == "delta" || engine == "consolidated", "unknown fixture engine");
    require(mode == "before_join" || mode == "after_join", "unknown rollback preparation");
    constexpr std::int64_t rows = 100'000;
    constexpr std::int64_t columns = 30;
    constexpr std::size_t wide_page = 4;
    constexpr std::size_t equi_join = 5;
    constexpr std::size_t repetitions = 16;
    static_assert(kWorkloads[wide_page] == "wide_page" && kWorkloads[equi_join] == "equi_join");
    const Options scenario{engine, "durable", "single", rows, columns, argv[1]};
    const auto data = fixture(scenario, rows);
    require(std::filesystem::is_regular_file(argv[1]), "missing seeded main file");
    std::array<Native, 1> owners{
        take(Native::open(scenario.prefix, scenario.paged_consolidation, scenario.one_worker))};
    auto& owner = owners.front();
    const std::span<Native> owner_span{owners};

    // Warm the catalog extent on this reopened owner without publishing a change.
    // The failed duplicate CREATE goes through its ordinary catalog-accounting admission.
    const auto true_start = Clock::now();
    const auto duplicate = owner.execute(schema(columns));
    require(!duplicate && duplicate.error().code == ErrorCode::constraint &&
                duplicate.error().message == "table already exists",
            "duplicate schema admission differs");
    const auto accounting_ns = elapsed(true_start);

    // Prime the exact point witness and cover the JOIN operands as in the stock workload.
    for (std::size_t run = 0; run < 6; ++run) {
        require(read_workload(owner_span, data, kPointWorkload) == data.expected[kPointWorkload],
                "primed point differs from stock cells");
    }
    const auto window_started = Clock::now();
    for (std::size_t run = 0; run < 6; ++run) {
        require(read_workload(owner_span, data, wide_page) == data.expected[wide_page],
                "window differs from stock cells");
    }
    const auto window_ns = elapsed(window_started);
    std::int64_t join_ns = 0;
    if (mode == "after_join") {
        const auto started = Clock::now();
        for (std::size_t run = 0; run < 6; ++run) {
            require(read_workload(owner_span, data, equi_join) == data.expected[equi_join],
                    "join differs from stock cells");
        }
        join_ns = elapsed(started);
    }

    const std::array<Value, 2> change{std::int64_t{-1'000'000}, data.point};
    std::array<std::int64_t, repetitions + 1> times{};
    for (auto& sample : times) {
        const auto started = Clock::now();
        take(begin(owner));
        take(owner.execute(kUpdate, change));
        require(owner.changes() == 1, "rollback must stage exactly one change");
        take(rollback(owner));
        sample = elapsed(started);
        require(read_workload(owner_span, data, kPointWorkload) == data.expected[kPointWorkload],
                "rollback changed the exact point cells");
    }

    std::cout << "{\"oracle\":\"stock_point_window_join_rollback_exact\",\"mode\":\"" << mode
              << "\",\"accounting_ns\":" << accounting_ns << ",\"window_ns\":" << window_ns
              << ",\"join_ns\":" << join_ns << ",\"point_digest\":\"" << std::hex
              << digest(data.expected[kPointWorkload]) << "\",\"window_digest\":\""
              << digest(data.expected[wide_page]) << "\",\"join_digest\":\""
              << (mode == "after_join" ? digest(data.expected[equi_join]) : 0) << std::dec
              << "\",\"rollback_first_ns\":" << times.front() << ",\"rollback_warm_samples_ns\":[";
    for (std::size_t i = 1; i < times.size(); ++i) {
        if (i != 1) {
            std::cout << ',';
        }
        std::cout << times[i];
    }
    std::cout << "]}\n";
    return std::cout ? 0 : 1;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
