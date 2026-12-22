// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "reference_measurement.hpp"
#include "reference_native.hpp"
#include "reference_scale_sql.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Value;
using glifistore::bench::Native;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;

enum class Kind { using_keys, natural, on };

struct Profile {
    std::string_view name;
    Kind kind;
    std::size_t left;
    std::size_t right;
    std::size_t groups;
    std::size_t repetitions;
    bool check_on_work_limit = false;
};

constexpr std::array profiles{
    Profile{"using-small", Kind::using_keys, 16, 8, 8, 32},
    Profile{"using-inline", Kind::using_keys, 4'096, 64, 32, 7},
    Profile{"natural-inline", Kind::natural, 4'096, 64, 32, 7},
    Profile{"using-paged", Kind::using_keys, 20'000, 20'000, 10'000, 5, true},
    Profile{"natural-paged", Kind::natural, 20'000, 20'000, 20'000, 5},
    Profile{"on-small", Kind::on, 16, 8, 8, 32},
    Profile{"on-selective", Kind::on, 1'024, 1'024, 1'024, 3},
    Profile{"on-skew", Kind::on, 512, 256, 8, 5},
};

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void take(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

[[nodiscard]] std::int64_t elapsed(Clock::time_point started) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
}

[[nodiscard]] std::size_t left_group(const Profile& profile, std::size_t ordinal) noexcept {
    const auto group = ordinal % profile.groups;
    // Every seventeenth left row has a complete key absent from the right source.
    return ordinal % 17 == 0 ? group + profile.groups : group;
}

[[nodiscard]] std::array<std::int64_t, 2> key(std::size_t group) noexcept {
    const auto first =
        group == 0 ? std::numeric_limits<std::int64_t>::min() : static_cast<std::int64_t>(group / 4) - 2'000;
    const auto second =
        group == 1 ? std::numeric_limits<std::int64_t>::max() : static_cast<std::int64_t>(group % 4) - 2;
    return {first, second};
}

[[nodiscard]] std::int64_t payload(std::size_t ordinal, bool right) noexcept {
    const auto value = static_cast<std::int64_t>(ordinal);
    return right ? value - 17 : 23 - value;
}

[[nodiscard]] std::string_view from(Kind kind) noexcept {
    switch (kind) {
    case Kind::using_keys:
        return " FROM compound_left a JOIN compound_right b USING (k,q)";
    case Kind::natural:
        return " FROM compound_left a NATURAL JOIN compound_right b";
    case Kind::on:
        return " FROM compound_left a JOIN compound_right b ON a.k=b.k AND a.q=b.q";
    }
    return {};
}

[[nodiscard]] std::string_view operator_name(Kind kind) noexcept {
    switch (kind) {
    case Kind::using_keys:
        return "using";
    case Kind::natural:
        return "natural";
    case Kind::on:
        return "on";
    }
    return {};
}

template <typename Engine> void insert(Engine& owner, const Profile& profile, bool right) {
    constexpr std::size_t batch = 256;
    const auto count = right ? profile.right : profile.left;
    const auto prefix = right ? "INSERT INTO compound_right VALUES " : "INSERT INTO compound_left VALUES ";
    std::vector<Value> parameters;
    parameters.reserve(batch * 4);
    for (std::size_t first = 0; first < count; first += batch) {
        const auto rows = std::min(batch, count - first);
        std::string statement(prefix);
        parameters.clear();
        for (std::size_t relative = 0; relative < rows; ++relative) {
            if (relative != 0) {
                statement += ',';
            }
            statement += "(?,?,?,?)";
            const auto ordinal = first + relative;
            const auto group = right ? ordinal % profile.groups : left_group(profile, ordinal);
            const auto tuple = key(group);
            parameters.emplace_back(static_cast<std::int64_t>(ordinal));
            parameters.emplace_back(tuple[0]);
            parameters.emplace_back(tuple[1]);
            parameters.emplace_back(payload(ordinal, right));
        }
        take(owner.execute(statement, parameters));
        require(std::cmp_equal(owner.changes(), rows), "insert affected-row count differs");
    }
}

template <typename Engine> [[nodiscard]] Engine open(std::string_view path, bool consolidated) {
    if constexpr (std::same_as<Engine, Native>) {
        return take(Native::open(path, consolidated, true));
    } else {
        auto owner = take(Reference::open(path, true));
        require(owner.settings().journal_mode == "wal", "reference is not in WAL mode");
        return owner;
    }
}

template <typename Engine> void seed(std::string_view path, const Profile& profile, bool consolidated) {
    auto owner = open<Engine>(path, consolidated);
    take(owner.execute("CREATE TABLE compound_left (lid BIGINT NOT NULL,k BIGINT NOT NULL,"
                       "q BIGINT NOT NULL,lp BIGINT NOT NULL)"));
    take(owner.execute("CREATE TABLE compound_right (rid BIGINT NOT NULL,k BIGINT NOT NULL,"
                       "q BIGINT NOT NULL,rp BIGINT NOT NULL)"));
    take(glifistore::bench::begin(owner));
    insert(owner, profile, false);
    insert(owner, profile, true);
    take(glifistore::bench::commit(owner));
    if constexpr (std::same_as<Engine, Native>) {
        if (consolidated) {
            take(owner.consolidate());
        }
    } else {
        take(owner.checkpoint());
    }
}

[[nodiscard]] std::size_t verify(const Profile& profile, const QueryResult& output) {
    constexpr std::array<std::string_view, 6> labels{"lid", "rid", "k", "q", "lp", "rp"};
    require(std::ranges::equal(output.columns, labels), "compound result labels differ");
    std::size_t result_ordinal = 0;
    for (std::size_t left = 0; left < profile.left; ++left) {
        const auto group = left_group(profile, left);
        if (group >= profile.groups) {
            continue;
        }
        const auto tuple = key(group);
        for (std::size_t right = group; right < profile.right; right += profile.groups) {
            require(result_ordinal < output.rows.size(), "compound result omits a matching pair");
            const std::array<Value, 6> expected{static_cast<std::int64_t>(left),
                                                static_cast<std::int64_t>(right),
                                                tuple[0],
                                                tuple[1],
                                                payload(left, false),
                                                payload(right, true)};
            require(std::ranges::equal(output.rows[result_ordinal].values, expected),
                    "compound matching cell or requested pair order differs");
            ++result_ordinal;
        }
    }
    require(result_ordinal == output.rows.size() && result_ordinal != 0,
            "compound result contains an unexpected pair");
    return result_ordinal;
}

template <typename Engine>
[[nodiscard]] std::string_view verify_failure(Engine& owner, const Profile& profile) {
    if constexpr (std::same_as<Engine, Native>) {
        const auto failed =
            owner.query("SELECT 1 / 0" + std::string(from(profile.kind)) + " FETCH FIRST 1 ROW ONLY");
        require(!failed && failed.error().code == ErrorCode::invalid_argument &&
                    failed.error().message == "invalid BIGINT division",
                "compound query first projection failure differs");
        if (profile.check_on_work_limit) {
            const auto limited =
                owner.query("SELECT 1 / 0" + std::string(from(Kind::on)) + " FETCH FIRST 1 ROW ONLY");
            require(!limited && limited.error().code == ErrorCode::limit &&
                        limited.error().message == "statement exceeds 10 million execution steps",
                    "ordinary ON work limit must precede projection failure at large scale");
            return "projection-and-work-limit";
        }
        return "projection";
    } else {
        // The reference has different division-by-zero and execution-budget contracts.
        return "not-applicable";
    }
}

struct LayoutWitness {
    std::array<std::uint64_t, 2> consolidated{};
    std::array<bool, 2> physical{};
};

/// Inspect the actual installed descriptors only after the measured query owner has retired.
[[nodiscard]] LayoutWitness observe_native_layout(std::string_view path, const Profile& profile,
                                                  bool consolidated) {
    const auto file = take(glifistore::storage::paged::File::open_or_create(std::filesystem::path(path)));
    const auto metadata = take(glifistore::detail::read_paged_catalog_metadata(*file));
    require(metadata.tables.size() == 2, "compound physical catalog table count differs");
    LayoutWitness result;
    constexpr std::array<std::string_view, 2> names{"compound_left", "compound_right"};
    const std::array<std::size_t, 2> counts{profile.left, profile.right};
    for (std::size_t slot = 0; slot < names.size(); ++slot) {
        const auto table = std::ranges::find(metadata.tables, names[slot],
                                             &glifistore::detail::PagedCatalogTableReference::name);
        require(table != metadata.tables.end(), "compound physical catalog source missing");
        const auto rows = table->table.consolidated_rows;
        require(rows == (consolidated ? counts[slot] : 0U), "compound consolidation extent differs");
        result.consolidated[slot] = rows;
        result.physical[slot] = !table->table.segment_manifest.is_null();
        require(result.physical[slot] == consolidated, "compound physical segment placement differs");
    }
    return result;
}

template <typename Engine>
void run(std::string_view path, const Profile& profile, std::string_view mode, bool consolidated) {
    const auto setup = Clock::now();
    seed<Engine>(path, profile, consolidated);
    const auto setup_ns = elapsed(setup);
    const auto reopen = Clock::now();
    std::optional<Engine> owner{open<Engine>(path, consolidated)};
    const auto reopen_ns = elapsed(reopen);
    const auto sql =
        "SELECT a.lid,b.rid,a.k,a.q,a.lp,b.rp" + std::string(from(profile.kind)) + " ORDER BY a.lid,b.rid";
    std::vector<std::int64_t> samples;
    samples.reserve(profile.repetitions);
    std::size_t matches = 0;
    const auto before = take(glifistore::bench::capture_metrics());
    const auto total = Clock::now();
    for (std::size_t sample = 0; sample < profile.repetitions; ++sample) {
        const auto started = Clock::now();
        const auto result = take(owner->query(sql));
        const auto duration = elapsed(started);
        matches = verify(profile, result);
        samples.push_back(duration);
    }
    const auto total_ns = elapsed(total);
    const auto after = take(glifistore::bench::capture_metrics());
    const auto failure = verify_failure(*owner, profile);
    owner.reset();
    std::optional<LayoutWitness> layout;
    if constexpr (std::same_as<Engine, Native>) {
        layout.emplace(observe_native_layout(path, profile, consolidated));
    }
    std::cout << "{\"mode\":\"" << mode << "\",\"profile\":\"" << profile.name << "\",\"operator\":\""
              << operator_name(profile.kind) << "\",\"left_rows\":" << profile.left
              << ",\"right_rows\":" << profile.right << ",\"groups\":" << profile.groups
              << ",\"matches\":" << matches << ",\"repetitions\":" << profile.repetitions
              << ",\"setup_ns\":" << setup_ns << ",\"reopen_ns\":" << reopen_ns
              << ",\"total_ns\":" << total_ns << ",\"before_peak_rss_bytes\":" << before.memory.peak_bytes
              << ",\"samples_ns\":[";
    for (std::size_t sample = 0; sample < samples.size(); ++sample) {
        if (sample != 0) {
            std::cout << ',';
        }
        std::cout << samples[sample];
    }
    std::cout << "],\"process_metrics\":";
    take(glifistore::bench::write_process_metrics(std::cout, before, after, total_ns));
    std::cout << ",\"layout\":";
    if (layout) {
        std::cout << "{\"consolidated_rows\":[" << layout->consolidated[0] << ',' << layout->consolidated[1]
                  << "],\"physical_segments\":[" << (layout->physical[0] ? "true" : "false") << ','
                  << (layout->physical[1] ? "true" : "false") << "]}";
    } else {
        std::cout << "null";
    }
    std::cout << ",\"first_error\":\"" << failure << "\",\"oracle\":\"all-cells-verified\"}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: compound_join_probe mode profile path");
    const std::string_view mode(argv[1]);
    const auto profile = std::ranges::find(profiles, std::string_view(argv[2]), &Profile::name);
    require(profile != profiles.end(), "unknown bounded compound profile");
    const std::string_view path(argv[3]);
    require(!path.empty() && !std::filesystem::exists(path), "probe requires an unused private database");
    if (mode == "reference") {
        run<Reference>(path, *profile, mode, false);
    } else {
        require(mode == "native-delta" || mode == "native-consolidated", "invalid compound mode");
        run<Native>(path, *profile, mode, mode == "native-consolidated");
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
