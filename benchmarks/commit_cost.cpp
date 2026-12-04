// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "glifistore/storage/snapshot_file.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::Result;
using Clock = std::chrono::steady_clock;
constexpr std::size_t kMaximumBytes = 4 * 1024 * 1024;
constexpr std::size_t kMaximumIterations = 9;
constexpr std::size_t kRows = 128;
static_assert(Clock::is_steady);

enum class Action { benchmark, help, self_test };

struct Options {
    Action action = Action::benchmark;
    std::optional<std::filesystem::path> directory;
    std::size_t iterations = 3;
    std::size_t maximum_bytes = kMaximumBytes;
};

struct Sample {
    std::int64_t elapsed_ns = 0;
    std::uintmax_t main_growth = 0;
    std::uintmax_t wal_resident = 0;
};

struct Statistics {
    std::int64_t minimum = 0;
    std::int64_t median = 0;
    std::int64_t maximum = 0;
};

struct Group {
    std::string_view mode;
    std::size_t requested_bytes = 0;
    std::size_t payload_bytes = 0;
    std::vector<Sample> samples;
};

struct SnapshotInfo {
    std::uint64_t generation;
    std::size_t payload_bytes;
};

/// Parses a complete unsigned decimal argument.
[[nodiscard]] Result<std::size_t> parse_number(std::string_view text) {
    if (text.empty()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "expected an unsigned decimal integer"});
    }
    std::size_t value = 0;
    const auto converted = std::from_chars(text.data(), text.data() + text.size(), value);
    if (converted.ec != std::errc{} || converted.ptr != text.data() + text.size()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "expected an unsigned decimal integer"});
    }
    return value;
}

/// Selects one benchmark action and validates size and iteration controls.
[[nodiscard]] Result<Options> parse_arguments(std::span<const std::string_view> arguments) {
    Options options;
    if (arguments.size() == 1 && (arguments[0] == "--help" || arguments[0] == "--self-test")) {
        options.action = arguments[0] == "--help" ? Action::help : Action::self_test;
        return options;
    }
    bool iterations_seen = false;
    bool maximum_seen = false;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const auto name = arguments[index];
        if ((name != "--directory" && name != "--iterations" && name != "--max-bytes") ||
            index + 1 == arguments.size()) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "unknown option or missing option value"});
        }
        const auto value = arguments[++index];
        if (name == "--directory") {
            if (options.directory || value.empty()) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "directory must be nonempty and specified once"});
            }
            options.directory = std::filesystem::path(std::string(value));
            continue;
        }
        auto number = parse_number(value);
        if (!number) {
            return std::unexpected(number.error());
        }
        if (name == "--iterations") {
            if (iterations_seen || *number == 0 || *number > kMaximumIterations || *number % 2 == 0) {
                return std::unexpected(Error{ErrorCode::invalid_argument,
                                             "iterations must be specified once and be odd in 1..9"});
            }
            iterations_seen = true;
            options.iterations = *number;
        } else {
            if (maximum_seen || *number > kMaximumBytes) {
                return std::unexpected(Error{ErrorCode::invalid_argument,
                                             "max-bytes must be specified once and be in 0..4194304"});
            }
            maximum_seen = true;
            options.maximum_bytes = *number;
        }
    }
    return options;
}

class Scratch {
    class Token {
        friend class Scratch;
        Token() = default;

      public:
        Token(const Token&) = default;
    };

  public:
    /// Stores the candidate scratch path before ownership is acquired.
    Scratch(Token, std::filesystem::path directory) : directory_(std::move(directory)) {}

    /// Attempts to remove only the owned scratch directory during cleanup.
    ~Scratch() {
        if (owned_) {
            std::error_code ignored;
            std::filesystem::remove_all(directory_, ignored);
        }
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    /// Creates the benchmark parent and reserves a unique private child.
    [[nodiscard]] static Result<std::unique_ptr<Scratch>> create(const Options& options) {
        std::filesystem::path parent;
        if (options.directory) {
            parent = *options.directory;
        } else {
            const char* home_directory = std::getenv("HOME");
            if (!home_directory) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "set --directory when HOME is unavailable"});
            }
            parent = std::filesystem::path(home_directory) / ".cache/glifistore-benchmarks";
        }
        std::error_code error;
        std::filesystem::create_directories(parent, error);
        if (error) {
            return std::unexpected(
                Error{ErrorCode::io, "cannot create benchmark parent: " + error.message()});
        }
        const auto stamp = Clock::now().time_since_epoch().count();
        for (unsigned attempt = 0; attempt < 32; ++attempt) {
            auto child = parent / ("commit-cost-" + std::to_string(stamp) + "-" + std::to_string(attempt));
            auto owner = std::make_unique<Scratch>(Token{}, std::move(child));
            if (std::filesystem::create_directory(owner->directory_, error)) {
                owner->owned_ = true;
                return owner;
            }
            if (error) {
                return std::unexpected(
                    Error{ErrorCode::io, "cannot create owned benchmark scratch: " + error.message()});
            }
        }
        return std::unexpected(Error{ErrorCode::busy, "cannot acquire a unique benchmark directory"});
    }

    /// Borrows the path of the reserved scratch directory.
    [[nodiscard]] const std::filesystem::path& directory() const noexcept {
        return directory_;
    }

    /// Removes the owned directory and reports cleanup failures.
    [[nodiscard]] Result<void> cleanup() {
        if (!owned_) {
            return {};
        }
        std::error_code error;
        std::filesystem::remove_all(directory_, error);
        if (error) {
            return std::unexpected(Error{ErrorCode::io, "benchmark cleanup failed: " + error.message()});
        }
        owned_ = false;
        return {};
    }

  private:
    std::filesystem::path directory_;
    bool owned_ = false;
};

/// Derives the matching WAL path for a benchmark database.
std::filesystem::path wal_path(const std::filesystem::path& path) {
    auto result = path;
    result += ".wal";
    return result;
}

/// Reads the file extent and converts inspection failures to checked errors.
[[nodiscard]] Result<std::uintmax_t> observe_size(const std::filesystem::path& path) {
    std::error_code error;
    const auto bytes = std::filesystem::file_size(path, error);
    if (error) {
        return std::unexpected(
            Error{ErrorCode::io, "cannot observe benchmark file size: " + error.message()});
    }
    return bytes;
}

/// Removes the benchmark's main file and its WAL.
[[nodiscard]] Result<void> remove_pair(const std::filesystem::path& path) {
    for (const auto& file : {path, wal_path(path)}) {
        std::error_code error;
        const bool removed = std::filesystem::remove(file, error);
        if (error || !removed) {
            return std::unexpected(Error{ErrorCode::io, "cannot remove owned benchmark file"});
        }
    }
    return {};
}

/// Times only the supplied commit operation and verifies its affected rows and file extents.
template <typename Function>
    requires(std::same_as<std::invoke_result_t<Function&>, Result<void>> ||
             std::same_as<std::invoke_result_t<Function&>, Result<glifistore::QueryResult>>)
[[nodiscard]] Result<Sample> measure(const std::filesystem::path& path, Function&& function) {
    const auto before = observe_size(path);
    if (!before) {
        return std::unexpected(before.error());
    }
    const auto start = Clock::now();
    const auto outcome = std::invoke(function);
    const auto stop = Clock::now();
    if (!outcome) {
        return std::unexpected(outcome.error());
    }
    if constexpr (std::same_as<typename std::remove_cvref_t<decltype(outcome)>::value_type,
                               glifistore::QueryResult>) {
        if (outcome->affected_rows != 1) {
            return std::unexpected(
                Error{ErrorCode::corruption, "benchmark UPDATE did not affect exactly one row"});
        }
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
    if (elapsed < 0) {
        return std::unexpected(Error{ErrorCode::corruption, "steady clock moved backwards"});
    }
    const auto after = observe_size(path);
    const auto wal = observe_size(wal_path(path));
    if (!after || !wal) {
        return std::unexpected(!after ? after.error() : wal.error());
    }
    if (*after < *before || *wal != 0) {
        return std::unexpected(
            Error{ErrorCode::corruption, "successful commit violated the observed file contract"});
    }
    return Sample{elapsed, *after - *before, *wal};
}

/// Reopens a snapshot and reads its generation and encoded length.
[[nodiscard]] Result<SnapshotInfo> snapshot_info(const std::filesystem::path& path) {
    auto file = glifistore::storage::SnapshotFile::open(path);
    if (!file) {
        return std::unexpected(file.error());
    }
    auto snapshot = (*file)->read();
    if (!snapshot) {
        return std::unexpected(snapshot.error());
    }
    return SnapshotInfo{snapshot->generation, snapshot->payload.size()};
}

/// Times raw snapshot commits and checks the final payload after reopen.
[[nodiscard]] Result<Group> run_snapshot(const std::filesystem::path& path, std::size_t bytes,
                                         std::size_t iterations) {
    Group group{"snapshot_commit", bytes, bytes, {}};
    group.samples.reserve(iterations);
    std::vector<std::byte> payload(bytes);
    for (std::size_t index = 0; index < payload.size(); ++index) {
        payload[index] = static_cast<std::byte>((index * 131 + 17) & 255U);
    }
    {
        auto file = glifistore::storage::SnapshotFile::open(path);
        if (!file) {
            return std::unexpected(file.error());
        }
        if (auto seeded = (*file)->commit(payload, 1); !seeded) {
            return std::unexpected(seeded.error());
        }
        for (std::size_t index = 0; index < iterations; ++index) {
            if (!payload.empty()) {
                payload[0] = static_cast<std::byte>(index + 1);
            }
            auto sample = measure(path, [&] { return (*file)->commit(payload, index + 2); });
            if (!sample) {
                return std::unexpected(sample.error());
            }
            group.samples.push_back(*sample);
        }
    }
    auto reopened = glifistore::storage::SnapshotFile::open(path);
    if (!reopened) {
        return std::unexpected(reopened.error());
    }
    auto observed = (*reopened)->read();
    if (!observed) {
        return std::unexpected(observed.error());
    }
    if (observed->generation != iterations + 1 || observed->payload != payload) {
        return std::unexpected(Error{ErrorCode::corruption, "raw snapshot verification failed"});
    }
    return group;
}

/// Distributes text bytes evenly with the remainder in the first rows.
std::size_t row_text_bytes(std::size_t requested, std::size_t index) noexcept {
    return requested / kRows + (index < requested % kRows ? 1U : 0U);
}

/// Assigns each row a reproducible repeated payload character.
char row_character(std::size_t index) noexcept {
    return static_cast<char>('a' + index % 26);
}

/// Seeds keyed SQL rows with deterministic text and zero-valued ticks.
[[nodiscard]] Result<void> setup_sql(const std::filesystem::path& path, std::size_t requested) {
    auto database = glifistore::Database::open(path, glifistore::DatabaseOptions{1});
    if (!database) {
        return std::unexpected(database.error());
    }
    auto created = database->execute(
        "CREATE TABLE samples (id BIGINT PRIMARY KEY, payload TEXT, tick BIGINT) STORAGE HYBRID");
    if (!created) {
        return std::unexpected(created.error());
    }
    std::string insert = "INSERT INTO samples VALUES ";
    std::vector<glifistore::Value> parameters;
    parameters.reserve(kRows);
    for (std::size_t index = 0; index < kRows; ++index) {
        if (index != 0) {
            insert += ',';
        }
        insert += '(' + std::to_string(index) + ", ?, 0)";
        parameters.emplace_back(std::string(row_text_bytes(requested, index), row_character(index)));
    }
    auto inserted = database->execute(insert, std::span<const glifistore::Value>(parameters));
    if (!inserted) {
        return std::unexpected(inserted.error());
    }
    if (inserted->affected_rows != kRows) {
        return std::unexpected(Error{ErrorCode::corruption, "benchmark setup inserted the wrong row count"});
    }
    return {};
}

/// Reopens the SQL fixture and checks every key, payload, and tick.
[[nodiscard]] Result<void> verify_sql(const std::filesystem::path& path, std::size_t requested,
                                      std::size_t iterations) {
    auto database = glifistore::Database::open(path, glifistore::DatabaseOptions{1});
    if (!database) {
        return std::unexpected(database.error());
    }
    auto selected = database->query("SELECT id, payload, tick FROM samples");
    if (!selected) {
        return std::unexpected(selected.error());
    }
    if (selected->rows.size() != kRows) {
        return std::unexpected(Error{ErrorCode::corruption, "benchmark row count changed"});
    }
    std::array<bool, kRows> seen{};
    for (const auto& row : *selected) {
        const auto id = row.get<std::int64_t>(0);
        const auto text = row.get<std::string>(1);
        const auto tick = row.get<std::int64_t>(2);
        if (!id || !text || !tick || id->get() < 0 || !std::in_range<std::size_t>(id->get())) {
            return std::unexpected(Error{ErrorCode::corruption, "benchmark row schema changed"});
        }
        const auto index = static_cast<std::size_t>(id->get());
        if (index >= kRows || seen[index] || text->get().size() != row_text_bytes(requested, index) ||
            !std::ranges::all_of(text->get(),
                                 [index](char value) { return value == row_character(index); }) ||
            tick->get() != (index == 0 ? static_cast<std::int64_t>(iterations) : 0)) {
            return std::unexpected(
                Error{ErrorCode::corruption, "benchmark logical data verification failed"});
        }
        seen[index] = true;
    }
    return {};
}

/// Measures staged commits or complete SQL updates and verifies their durable results.
[[nodiscard]] Result<Group> run_sql(const std::filesystem::path& path, std::size_t requested,
                                    std::size_t iterations, bool staged) {
    if (auto setup = setup_sql(path, requested); !setup) {
        return std::unexpected(setup.error());
    }
    const auto initial = snapshot_info(path);
    if (!initial) {
        return std::unexpected(initial.error());
    }
    Group group{staged ? "transaction_commit" : "database_execute", requested, initial->payload_bytes, {}};
    group.samples.reserve(iterations);
    {
        auto database = glifistore::Database::open(path, glifistore::DatabaseOptions{1});
        if (!database) {
            return std::unexpected(database.error());
        }
        for (std::size_t index = 0; index < iterations; ++index) {
            Result<Sample> sample = std::unexpected(Error{ErrorCode::closed, "sample not executed"});
            if (staged) {
                auto transaction = database->begin_transaction();
                if (!transaction) {
                    return std::unexpected(transaction.error());
                }
                auto updated = transaction->execute("UPDATE samples SET tick = tick + 1 WHERE id = 0");
                if (!updated) {
                    return std::unexpected(updated.error());
                }
                if (updated->affected_rows != 1) {
                    return std::unexpected(
                        Error{ErrorCode::corruption, "staged UPDATE did not affect one row"});
                }
                sample = measure(path, [&] { return transaction->commit(); });
            } else {
                sample = measure(path, [&] {
                    return database->execute("UPDATE samples SET tick = tick + 1 WHERE id = 0");
                });
            }
            if (!sample) {
                return std::unexpected(sample.error());
            }
            group.samples.push_back(*sample);
        }
    }
    if (auto verified = verify_sql(path, requested, iterations); !verified) {
        return std::unexpected(verified.error());
    }
    const auto final = snapshot_info(path);
    if (!final) {
        return std::unexpected(final.error());
    }
    if (final->payload_bytes != initial->payload_bytes ||
        final->generation != initial->generation + iterations) {
        return std::unexpected(
            Error{ErrorCode::corruption, "benchmark catalog size/generation verification failed"});
    }
    return group;
}

/// Computes sorted minimum, median and maximum times for a sample set.
[[nodiscard]] Result<Statistics> statistics(std::span<const Sample> samples) {
    if (samples.empty() || samples.size() > kMaximumIterations || samples.size() % 2 == 0) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "statistics require an odd bounded sample count"});
    }
    std::array<std::int64_t, kMaximumIterations> times{};
    for (std::size_t index = 0; index < samples.size(); ++index) {
        times[index] = samples[index].elapsed_ns;
    }
    std::sort(times.begin(), times.begin() + static_cast<std::ptrdiff_t>(samples.size()));
    return Statistics{times[0], times[samples.size() / 2], times[samples.size() - 1]};
}

/// Emits workload timings and the observed file extent changes.
[[nodiscard]] Result<void> print_group(const Group& group) {
    const auto summary = statistics(group.samples);
    if (!summary) {
        return std::unexpected(summary.error());
    }
    for (std::size_t index = 0; index < group.samples.size(); ++index) {
        const auto& sample = group.samples[index];
        std::cout << group.mode << ',' << group.requested_bytes << ',' << group.payload_bytes << ','
                  << index + 1 << ',' << group.samples.size() << ',' << sample.elapsed_ns << ','
                  << summary->minimum << ',' << summary->median << ',' << summary->maximum << ','
                  << sample.main_growth << ',' << sample.wal_resident << '\n';
    }
    std::cout.flush();
    if (!std::cout) {
        return std::unexpected(Error{ErrorCode::io, "cannot write benchmark CSV"});
    }
    return {};
}

/// Checks argument rejection and timing statistics against fixed expectations.
[[nodiscard]] Result<void> self_test() {
    constexpr std::array valid{std::string_view{"--max-bytes"}, std::string_view{"0"},
                               std::string_view{"--iterations"}, std::string_view{"9"}};
    const auto accepted = parse_arguments(valid);
    constexpr std::array invalid_even{std::string_view{"--iterations"}, std::string_view{"2"}};
    constexpr std::array invalid_limit{std::string_view{"--max-bytes"}, std::string_view{"4194305"}};
    constexpr std::array invalid_duplicate{std::string_view{"--iterations"}, std::string_view{"1"},
                                           std::string_view{"--iterations"}, std::string_view{"3"}};
    constexpr std::array missing{std::string_view{"--directory"}};
    const std::array samples{Sample{9, 0, 0}, Sample{1, 0, 0}, Sample{5, 0, 0}};
    const auto summary = statistics(samples);
    if (!accepted || accepted->maximum_bytes != 0 || accepted->iterations != 9 ||
        parse_arguments(invalid_even) || parse_arguments(invalid_limit) ||
        parse_arguments(invalid_duplicate) || parse_arguments(missing) || !summary || summary->minimum != 1 ||
        summary->median != 5 || summary->maximum != 9 || statistics({})) {
        return std::unexpected(Error{ErrorCode::corruption, "benchmark argument/statistic self-test failed"});
    }
    return {};
}

/// Runs raw, staged and complete commits on private fixtures across input sizes.
[[nodiscard]] Result<void> run(const Options& options) {
    auto scratch = Scratch::create(options);
    if (!scratch) {
        return std::unexpected(scratch.error());
    }
    constexpr std::array<std::size_t, 5> defaults{0, 64 * 1024, 256 * 1024, 1024 * 1024, kMaximumBytes};
    std::vector<std::size_t> sizes;
    for (const auto bytes : defaults) {
        if (bytes <= options.maximum_bytes) {
            sizes.push_back(bytes);
        }
    }
    if (sizes.back() != options.maximum_bytes) {
        sizes.push_back(options.maximum_bytes);
    }
    std::cout << "mode,requested_data_bytes,snapshot_payload_bytes,iteration,samples,elapsed_ns,min_ns,"
                 "median_ns,max_ns,main_growth_bytes,wal_resident_bytes\n";
    for (const auto bytes : sizes) {
        for (unsigned mode = 0; mode < 3; ++mode) {
            const auto path = (*scratch)->directory() /
                              ("case-" + std::to_string(bytes) + "-" + std::to_string(mode) + ".gsdb");
            auto group = mode == 0 ? run_snapshot(path, bytes, options.iterations)
                                   : run_sql(path, bytes, options.iterations, mode == 1);
            if (!group) {
                return std::unexpected(group.error());
            }
            if (auto printed = print_group(*group); !printed) {
                return printed;
            }
            if (auto removed = remove_pair(path); !removed) {
                return removed;
            }
        }
    }
    return (*scratch)->cleanup();
}

} // namespace

/// Parses the requested action and dispatches help, self-test or measurement.
int main(int argc, char** argv) {
    try {
        if (argc > 7) {
            std::cerr << "too many benchmark arguments\n";
            return 2;
        }
        std::array<std::string_view, 6> arguments{};
        std::size_t count = 0;
        for (int index = 1; index < argc; ++index) {
            arguments[count++] = argv[index];
        }
        const auto options = parse_arguments(std::span(arguments).first(count));
        if (!options) {
            std::cerr << options.error().message << '\n';
            return 2;
        }
        if (options->action == Action::help) {
            std::cout << "usage: glifistore_commit_benchmark [--directory PARENT] [--iterations ODD_1_TO_9] "
                         "[--max-bytes 0_TO_4194304]\n"
                         "       glifistore_commit_benchmark --self-test\n";
            std::cout.flush();
            return std::cout ? 0 : 1;
        }
        const auto outcome = options->action == Action::self_test ? self_test() : run(*options);
        if (!outcome) {
            std::cerr << outcome.error().message << '\n';
            return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "commit benchmark exceptional failure: " << error.what() << '\n';
        return 1;
    }
}
