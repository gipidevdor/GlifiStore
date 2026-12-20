// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the exact fixture, setup, admission and ranking oracle from the campaign.
// This standalone translation unit renames only the included entry point.
#define main reference_workloads_entry
#include "reference_workloads.cpp"
#undef main

namespace {

struct RankObservation {
    std::string_view stage;
    std::int64_t ns;
    std::uint64_t current_before;
    std::uint64_t peak_before;
    std::uint64_t current_after;
    std::uint64_t peak_after;
};

RankObservation rank_once(Native& owner, std::string_view stage, std::span<const std::int64_t> ranks) {
    const auto window_rows = static_cast<std::int64_t>(ranks.size());
    const std::array<Value, 1> limit{Value{window_rows}};
    const auto before = take(glifistore::bench::capture_metrics());
    const auto started = Clock::now();
    const auto output = take(owner.query(
        "SELECT id,ROW_NUMBER() OVER(ORDER BY score DESC,id) FROM sample WHERE id <= ? ORDER BY id", limit));
    const auto ns = elapsed(started);
    // Capture residency with the owning result still live, before verification.
    const auto after = take(glifistore::bench::capture_metrics());
    shape(output, window_rows, 2);
    for (std::size_t index = 0; index < ranks.size(); ++index) {
        const auto& row = output.rows[index];
        row_width(row, 2);
        require(std::cmp_equal(integer(row, 0), index + 1) && integer(row, 1) == ranks[index],
                "window rank differs from its sorting oracle");
    }
    require(ns > 0 && before.memory.peak_bytes <= after.memory.peak_bytes, "invalid ranking observation");
    return {stage,
            ns,
            before.memory.current_bytes,
            before.memory.peak_bytes,
            after.memory.current_bytes,
            after.memory.peak_bytes};
}

void owner_observations(const Options& scenario) {
    const auto window_rows = std::min(kWindowRows, scenario.rows);
    const auto sorted = score_order(window_rows);
    std::vector<std::int64_t> ranks(static_cast<std::size_t>(window_rows));
    for (std::int64_t index = 0; index < window_rows; ++index) {
        ranks[static_cast<std::size_t>(sorted[static_cast<std::size_t>(index)] - 1)] = index + 1;
    }
    std::vector<RankObservation> observations;
    observations.reserve(2 + static_cast<std::size_t>(scenario.operations));
    Setup setup;
    {
        const auto started = Clock::now();
        auto owner = open<Native>(scenario);
        setup = seed(owner, scenario, elapsed(started));
        observations.push_back(rank_once(owner, "initial_live", ranks));
    }
    const auto reopening = Clock::now();
    auto reopened = open<Native>(scenario);
    const auto reopen_ns = elapsed(reopening);
    observations.push_back(rank_once(reopened, "reopened_first", ranks));
    for (std::int64_t iteration = 0; iteration < scenario.operations; ++iteration) {
        observations.push_back(rank_once(reopened, "reopened_repeat", ranks));
    }
    const auto main_bytes = size_if_present(scenario.file);
    const auto wal_bytes = size_if_present(scenario.file.string() + ".wal");
    require(main_bytes > 0 && wal_bytes == 0, "ranking fixture did not end durable");
    std::cout << "{\"status\":\"ok\",\"oracle\":\"verified\",\"engine\":\"" << scenario.engine
              << "\",\"rows\":" << scenario.rows << ",\"operations\":" << scenario.operations
              << ",\"setup_open_ns\":" << setup.open_ns << ",\"setup_load_ns\":" << setup.load_ns
              << ",\"setup_commit_ns\":" << setup.commit_ns << ",\"consolidate_ns\":" << setup.consolidate_ns
              << ",\"reopen_ns\":" << reopen_ns << ",\"main_bytes\":" << main_bytes
              << ",\"wal_bytes\":" << wal_bytes << ",\"observations\":[";
    bool first = true;
    for (const auto& observed : observations) {
        if (!std::exchange(first, false)) {
            std::cout << ',';
        }
        std::cout << "{\"stage\":\"" << observed.stage << "\",\"ns\":" << observed.ns
                  << ",\"checked_rows\":" << window_rows
                  << ",\"current_before_bytes\":" << observed.current_before
                  << ",\"peak_before_bytes\":" << observed.peak_before
                  << ",\"current_after_bytes\":" << observed.current_after
                  << ",\"peak_after_bytes\":" << observed.peak_after << '}';
    }
    std::cout << "]}\n";
    require(static_cast<bool>(std::cout), "cannot encode rank observation");
}

} // namespace

int main(int argc, char** argv) try {
    const auto scenario = options(argc, argv);
    require(scenario.engine != "reference" && scenario.workload == "analytic" && scenario.operations == 3,
            "expected a native analytical rank-owner observation and three repeats");
    owner_observations(scenario);
    return 0;
} catch (const std::exception& error) {

    std::cerr << "Rank owner observation failed: " << error.what() << '\n';
    return 1;
}
