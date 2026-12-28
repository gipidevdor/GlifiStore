// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "storage/paged/file.hpp"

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
    bool metrics = false;
    std::string_view study{};
};

struct Sample {
    std::int64_t elapsed_ns = 0;
    std::uintmax_t main_growth = 0;
    std::uintmax_t wal_resident = 0;
    std::optional<glifistore::CommitMetrics> receipt = std::nullopt;
    std::int64_t maintenance_ns{};
    bool settled{};
};

struct Statistics {
    std::int64_t minimum = 0;
    std::int64_t median = 0;
    std::int64_t maximum = 0;
};

struct Group {
    std::string_view mode;
    std::size_t requested_bytes = 0;
    std::uint64_t file_bytes = 0;
    std::vector<Sample> samples;
};

struct FileInfo {
    std::uint64_t generation;
    std::uint64_t file_bytes;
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
        if (name == "--commit-metrics") {
            if (options.metrics) {
                return std::unexpected(
                    Error{ErrorCode::invalid_argument, "commit metrics must be specified once"});
            }
            options.metrics = true;
            continue;
        }
        if ((name != "--directory" && name != "--iterations" && name != "--max-bytes" &&
             name != "--checkpoint-study") ||
            index + 1 == arguments.size()) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "unknown option or missing option value"});
        }
        const auto value = arguments[++index];
        if (name == "--checkpoint-study") {
            if (!options.study.empty() ||
                (value != "synchronous" && value != "automatic" && value != "retained" &&
                 value != "deferred" && value != "each" && value != "four" && value != "eight")) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "invalid checkpoint study policy"});
            }
            options.study = value;
            continue;
        }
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
    options.metrics = options.metrics || !options.study.empty();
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

/// Report the native CommitProtocol identifier without depending on enum ordinals.
[[nodiscard]] constexpr std::string_view label(glifistore::CommitProtocol value) noexcept {
    using enum glifistore::CommitProtocol;
    switch (value) {
    case ordinary_redo:
        return "ordinary_redo";
    case retained_redo:
        return "retained_redo";
    case deferred_home:
        return "deferred_home";
    case cow_intent:
        return "cow_intent";
    case sealed_tail:
        return "sealed_tail";
    }
    return "unknown";
}

/// Report the native CommitFallback identifier without depending on enum ordinals.
[[nodiscard]] constexpr std::string_view label(glifistore::CommitFallback value) noexcept {
    using enum glifistore::CommitFallback;
    switch (value) {
    case none:
        return "none";
    case no_preference:
        return "no_preference";
    case anchor_mode:
        return "anchor_mode";
    case non_fresh_tail:
        return "non_fresh_tail";
    case predecessor_credits:
        return "predecessor_credits";
    case frame_threshold:
        return "frame_threshold";
    case page_roles:
        return "page_roles";
    }
    return "unknown";
}

/// Report the native CommitRetirement identifier without depending on enum ordinals.
[[nodiscard]] constexpr std::string_view label(glifistore::CommitRetirement value) noexcept {
    using enum glifistore::CommitRetirement;
    switch (value) {
    case none:
        return "none";
    case pending_retirement:
        return "pending_retirement";
    case incompatible_successor:
        return "incompatible_successor";
    case record_capacity:
        return "record_capacity";
    case profile_change:
        return "profile_change";
    case physical_capacity:
        return "physical_capacity";
    case logical_capacity:
        return "logical_capacity";
    }
    return "unknown";
}

using Receipt = std::optional<glifistore::CommitMetrics>;

/// Check the exact next owner and distinguish retained log bytes from acknowledged transfer counts.
[[nodiscard]] bool valid_receipt(const Receipt& receipt, std::uint64_t expected,
                                 std::uintmax_t resident) noexcept {
    using enum glifistore::CommitProtocol;
    return receipt && receipt->generation == expected && receipt->frames != 0 && receipt->wal.syncs != 0 &&
           (resident != 0) == (receipt->protocol == retained_redo || receipt->protocol == deferred_home ||
                               receipt->deferred_retirement);
}

/// Times only the supplied commit operation and verifies its affected rows and file extents.
template <typename Function>
    requires(std::same_as<std::invoke_result_t<Function&>, Result<void>> ||
             std::same_as<std::invoke_result_t<Function&>, Result<Receipt>> ||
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
    constexpr bool observed = std::same_as<std::invoke_result_t<Function&>, Result<Receipt>>;
    // Automatic deferred publication can retain WAL bytes for either SQL route.
    // Only the optional receipt identifies the protocol that owns that extent.
    if (*after < *before) {
        return std::unexpected(
            Error{ErrorCode::corruption, "successful commit violated the observed file contract"});
    }
    if constexpr (observed) {
        return Sample{elapsed, *after - *before, *wal, *outcome};
    }
    return Sample{elapsed, *after - *before, *wal};
}

/// Check the durable V3 generation and extent after releasing the SQL owner.
[[nodiscard]] Result<FileInfo> file_info(const std::filesystem::path& path) {
    namespace paged = glifistore::storage::paged;
    auto file = paged::File::open(path);
    if (!file) {
        return std::unexpected(std::move(file.error()));
    }
    const auto anchor = (*file)->anchor();
    if (!anchor) {
        return std::unexpected(anchor.error());
    }
    const auto size = paged::main_extent(anchor->high_water);
    if (!size) {
        return std::unexpected(size.error());
    }
    return FileInfo{anchor->generation, *size};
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
                                    std::size_t iterations, bool staged, bool metrics,
                                    std::string_view study) {
    if (auto setup = setup_sql(path, requested); !setup) {
        return std::unexpected(setup.error());
    }
    const auto initial = file_info(path);
    if (!initial) {
        return std::unexpected(initial.error());
    }
    Group group{staged ? "transaction_commit" : "database_execute", requested, initial->file_bytes, {}};
    group.samples.reserve(iterations);
    {
        auto database = glifistore::Database::open(
            path, glifistore::DatabaseOptions{.max_workers = 1,
                                              .retain_small_redo = study == "retained",
                                              .enable_deferred_checkpoint = study == "deferred",
                                              .enable_small_deferred_commit = study != "synchronous",
                                              .collect_commit_metrics = metrics});
        if (!database) {
            return std::unexpected(database.error());
        }
        if (!study.empty()) {
            if (auto ready = database->checkpoint(); !ready) {
                return std::unexpected(ready.error());
            }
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
                if (metrics) {
                    sample = measure(path, [&] { return transaction->commit_with_metrics(); });
                } else {
                    sample = measure(path, [&] { return transaction->commit(); });
                }
            } else {
                sample = measure(path, [&] {
                    return database->execute("UPDATE samples SET tick = tick + 1 WHERE id = 0");
                });
            }
            if (!sample) {
                return std::unexpected(sample.error());
            }
            if (metrics &&
                !valid_receipt(sample->receipt, initial->generation + index + 1, sample->wal_resident)) {
                return std::unexpected(
                    Error{ErrorCode::corruption, "commit receipt differs from the publication"});
            }
            if (!study.empty()) {
                const auto start = Clock::now();
                if (study == "each" || study == "four" || study == "eight") {
                    auto settled = database->checkpoint_if_needed(study == "each"   ? 1U
                                                                  : study == "four" ? 4U
                                                                                    : 8U);
                    if (!settled) {
                        return std::unexpected(settled.error());
                    }
                    sample->settled = *settled;
                }
                if (index + 1 == iterations) {
                    if (auto final = database->checkpoint(); !final) {
                        return std::unexpected(final.error());
                    }
                }
                sample->maintenance_ns =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
            }
            group.samples.push_back(*sample);
        }
    }
    if (auto verified = verify_sql(path, requested, iterations); !verified) {
        return std::unexpected(verified.error());
    }
    const auto final = file_info(path);
    if (!final) {
        return std::unexpected(final.error());
    }
    if (final->generation != initial->generation + iterations) {
        return std::unexpected(
            Error{ErrorCode::corruption, "benchmark catalog generation verification failed"});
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
[[nodiscard]] Result<void> print_group(const Group& group, std::string_view study) {
    const auto summary = statistics(group.samples);
    if (!summary) {
        return std::unexpected(summary.error());
    }
    for (std::size_t index = 0; index < group.samples.size(); ++index) {
        const auto& sample = group.samples[index];
        std::cout << group.mode << ',' << group.requested_bytes << ',' << group.file_bytes << ',' << index + 1
                  << ',' << group.samples.size() << ',' << sample.elapsed_ns << ',' << summary->minimum << ','
                  << summary->median << ',' << summary->maximum << ',' << sample.main_growth << ','
                  << sample.wal_resident;
        if (sample.receipt) {
            const auto& receipt = *sample.receipt;
            std::cout << ',' << receipt.generation << ',' << receipt.frames << ',' << label(receipt.protocol)
                      << ',' << label(receipt.fallback) << ',' << label(receipt.retirement) << ','
                      << receipt.deferred_retirement << ',' << receipt.read_overlap << ','
                      << receipt.prior_records << ',' << receipt.prior_wal_bytes;
            for (const auto& file : {receipt.main, receipt.wal}) {
                std::cout << ',' << file.write_bytes << ',' << file.writes << ',' << file.syncs << ','
                          << file.sync_wait_ns;
            }
            std::cout << ',' << receipt.read_gate_wait_ns << ',' << receipt.publication_ns;
            if (!study.empty()) {
                std::cout << ',' << study << ',' << sample.maintenance_ns << ',' << sample.settled << ','
                          << receipt.retirement_ns << ',' << receipt.schedule.writer_wait_ns << ','
                          << receipt.schedule.initial_gate_wait_ns << ',' << receipt.schedule.preparation_ns;
            }
        }
        std::cout << '\n';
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
    constexpr std::array enabled{std::string_view{"--commit-metrics"}};
    constexpr std::array repeated{enabled.front(), enabled.front()};
    const auto metrics = parse_arguments(enabled);
    constexpr std::array study_args{std::string_view{"--checkpoint-study"}, std::string_view{"four"}};
    constexpr std::array unknown{study_args.front(), std::string_view{"other"}};
    constexpr std::array twice{study_args.front(), study_args.back(), study_args.front(), study_args.back()};
    const auto study = parse_arguments(study_args);
    if (!study || !study->metrics || study->study != study_args.back() || parse_arguments(unknown) ||
        parse_arguments(twice) || parse_arguments(std::span{study_args}.first(1))) {
        return std::unexpected(Error{ErrorCode::corruption, "checkpoint policy self-test failed"});
    }
    glifistore::CommitMetrics sample{};
    sample.generation = 17;
    sample.frames = 1;
    sample.wal.syncs = 1;
    if (!metrics || !metrics->metrics || parse_arguments(repeated) || !accepted || accepted->metrics ||
        valid_receipt(std::nullopt, 17, 0) || valid_receipt(sample, 18, 0) || !valid_receipt(sample, 17, 0) ||
        valid_receipt(sample, 17, 1)) {
        return std::unexpected(Error{ErrorCode::corruption, "benchmark receipt self-test failed"});
    }
    sample.protocol = glifistore::CommitProtocol::deferred_home;
    if (valid_receipt(sample, 17, 0) || !valid_receipt(sample, 17, 1) ||
        label(sample.protocol) != "deferred_home") {
        return std::unexpected(Error{ErrorCode::corruption, "benchmark deferred receipt self-test failed"});
    }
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

/// Runs staged and complete SQL commits on private fixtures across input sizes.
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
    std::cout << "mode,requested_data_bytes,initial_main_bytes,iteration,samples,elapsed_ns,min_ns,"
                 "median_ns,max_ns,main_growth_bytes,wal_resident_bytes";
    if (options.metrics) {
        std::cout
            << ",generation,frames,protocol,fallback,retirement,deferred_retirement,read_overlap,"
               "prior_records,prior_wal_bytes,main_write_bytes,main_writes,main_syncs,main_sync_wait_ns,"
               "wal_write_bytes,wal_writes,wal_syncs,wal_sync_wait_ns,read_gate_wait_ns,publication_ns";
        if (!options.study.empty()) {
            std::cout << ",policy,maintenance_ns,conditional_settled,retirement_ns,writer_wait_ns,"
                         "initial_gate_wait_ns,preparation_ns";
        }
    }
    std::cout << '\n';
    for (const auto bytes : sizes) {
        for (unsigned mode = 0; mode < (options.metrics ? 1U : 2U); ++mode) {
            const auto path = (*scratch)->directory() /
                              ("case-" + std::to_string(bytes) + "-" + std::to_string(mode) + ".gsdb");
            auto group = run_sql(path, bytes, options.iterations, mode == 0, options.metrics, options.study);
            if (!group) {
                return std::unexpected(group.error());
            }
            if (auto printed = print_group(*group, options.study); !printed) {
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
        if (argc > 10) {
            std::cerr << "too many benchmark arguments\n";
            return 2;
        }
        std::array<std::string_view, 9> arguments{};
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
                         "[--max-bytes 0_TO_4194304] [--commit-metrics] "
                         "[--checkpoint-study synchronous|automatic|retained|deferred|each|four|eight]\n"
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
