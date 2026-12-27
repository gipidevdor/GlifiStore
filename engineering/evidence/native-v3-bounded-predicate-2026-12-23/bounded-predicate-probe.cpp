// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "reference_measurement.hpp"
#include "reference_scale_sql.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <barrier>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <latch>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;
constexpr std::array<std::string_view, 2> kNames{"sample_a", "sample_b"};
constexpr std::array<std::string_view, 2> kUpdates{
    "UPDATE sample_a SET v1=v1+1,v2=v2-1 WHERE id>=? AND id<=?",
    "UPDATE sample_b SET v1=v1+1,v2=v2-1 WHERE id>=? AND id<=?"};
constexpr std::int64_t kMaxOperations = 128;
constexpr std::int64_t kMaxPointRows = 100'000;

void require(bool condition, std::string_view diagnostic) {
    if (!condition) {
        throw std::runtime_error(std::string(diagnostic));
    }
}

template <class T> T take(Result<T> result) {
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

[[nodiscard]] std::int64_t elapsed(Clock::time_point started) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
}

[[nodiscard]] std::int64_t positive(std::string_view text, std::int64_t cap) {
    std::int64_t result = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && result > 0 &&
                result <= cap,
            "invalid bounded probe coordinate");
    return result;
}

struct Mode {
    std::string_view name;
    bool group = false;
    bool cow = false;
    bool deferred = false;
    bool external = false;
};

[[nodiscard]] Mode mode_at(std::string_view name) {
    if (name == "ordinary") {
        return {name};
    }
    if (name == "group-cow") {
        return {.name = name, .group = true, .cow = true};
    }
    if (name == "group-deferred") {
        return {.name = name, .group = true, .cow = true, .deferred = true};
    }
    require(name == "reference", "unknown measured profile");
    return {.name = name, .external = true};
}

/// The same probe source builds against the exact earlier public options.
template <class Options = DatabaseOptions>
[[nodiscard]] Database open_native(const std::filesystem::path& path, Mode mode = {"ordinary"}) {
    Options options{.max_workers = 1};
    if constexpr (requires { options.enable_group_commit = true; }) {
        options.enable_group_commit = mode.group;
    } else {
        require(!mode.group, "preceding source has no grouped commit mode");
    }
    if constexpr (requires { options.enable_cow_commit = true; }) {
        options.enable_cow_commit = mode.cow;
    } else {
        require(!mode.cow, "preceding source has no COW commit mode");
    }
    if constexpr (requires { options.enable_deferred_checkpoint = true; }) {
        options.enable_deferred_checkpoint = mode.deferred;
    } else {
        require(!mode.deferred, "preceding source has no deferred checkpoint mode");
    }
    return take(Database::open(path, options));
}

[[nodiscard]] Reference open_reference(const std::filesystem::path& path) {
    auto reference = take(Reference::open(path.string(), true));
    require(reference.settings().journal_mode == "wal", "reference did not retain WAL mode");
    return reference;
}

class NativeSession {
  public:
    explicit NativeSession(const std::filesystem::path& path, Mode mode) : owner_(open_native(path, mode)) {}

    void begin() {
        transaction_.emplace(take(owner_.begin_transaction()));
    }

    void commit() {
        take(transaction_->commit());
        transaction_.reset();
    }

    void execute(std::string_view sql, std::span<const Value> parameters = {}) {
        changed_ = take(transaction_->execute(sql, parameters)).affected_rows;
    }

    [[nodiscard]] std::uint64_t changes() const noexcept {
        return changed_;
    }

    void checkpoint() {
        take(owner_.checkpoint());
    }

  private:
    Database owner_;
    std::optional<Transaction> transaction_;
    std::uint64_t changed_ = 0;
};

class ExternalSession {
  public:
    explicit ExternalSession(const std::filesystem::path& path, Mode) : owner_(open_reference(path)) {}

    void begin() {
        take(owner_.execute("BEGIN"));
    }

    void commit() {
        take(owner_.execute("COMMIT"));
    }

    void execute(std::string_view sql, std::span<const Value> parameters = {}) {
        take(owner_.execute(sql, parameters));
    }

    [[nodiscard]] auto changes() const noexcept {
        return owner_.changes();
    }

    void checkpoint() {
        take(owner_.checkpoint());
    }

  private:
    Reference owner_;
};

[[nodiscard]] std::string insert_sql(std::string_view table, std::int64_t rows, std::int64_t width) {
    std::string sql = "INSERT INTO " + std::string(table) + " VALUES ";
    for (std::int64_t row = 0; row < rows; ++row) {
        if (row != 0) {
            sql += ',';
        }
        sql += '(';
        for (std::int64_t column = 0; column < width; ++column) {
            if (column != 0) {
                sql += ',';
            }
            sql += '?';
        }
        sql += ')';
    }
    return sql;
}

/// Reuse one bound INSERT shape for the two fixtures.
template <class Owner, class Cell>
void insert_rows(Owner& owner, std::string_view table, std::int64_t rows, std::int64_t width,
                 std::int64_t batch, const Cell& cell) {
    const auto full_sql = insert_sql(table, batch, width);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(batch * width));
    for (std::int64_t offset = 0; offset < rows;) {
        const auto count = std::min(batch, rows - offset);
        values.clear();
        for (std::int64_t row = offset + 1; row <= offset + count; ++row) {
            for (std::int64_t column = 0; column < width; ++column) {
                values.emplace_back(cell(row, column));
            }
        }
        const auto sql = count == batch ? full_sql : insert_sql(table, count, width);
        owner.execute(sql, values);
        require(std::cmp_equal(owner.changes(), count), "fixture insert cardinality differs");
        offset += count;
    }
}

[[nodiscard]] std::int64_t point_cell(std::int64_t row, std::int64_t column) noexcept {
    return column == 0 ? row * 2 - 1 : column == 1 ? row * 2 : -row;
}

template <class Session> void seed_point(const std::filesystem::path& path, std::int64_t rows) {
    Session owner(path, {"ordinary"});
    owner.begin();
    for (const auto table : kNames) {
        owner.execute("CREATE TABLE " + std::string(table) +
                      " (id INTEGER PRIMARY KEY NOT NULL, v1 BIGINT NOT NULL, v2 "
                      "BIGINT NOT NULL)");
        insert_rows(owner, table, rows, 3, 64, point_cell);
    }
    owner.commit();
    owner.checkpoint();
}

struct Edit {
    std::size_t table;
    std::int64_t key;
};

[[nodiscard]] Edit edit_at(std::size_t operation, std::int64_t rows) noexcept {
    const auto slots = (rows - rows / 2) / 3;
    const auto offset = static_cast<std::int64_t>(operation / 2) * 7919 % slots;
    return {operation % 2, point_cell(rows / 2 + 3 * offset + 1, 0)};
}

using ExpectedEdits = std::array<std::vector<bool>, 2>;

[[nodiscard]] ExpectedEdits expected_edits(std::int64_t rows, std::size_t operations) {
    ExpectedEdits edited{std::vector<bool>(static_cast<std::size_t>(rows)),
                         std::vector<bool>(static_cast<std::size_t>(rows))};
    for (std::size_t index = 0; index < operations; ++index) {
        const auto edit = edit_at(index, rows);
        const auto first = static_cast<std::size_t>((edit.key - 1) / 2);
        for (auto key = first; key < first + 3; ++key) {
            require(!edited[edit.table][key], "fixture writer predicates must be disjoint");
            edited[edit.table][key] = true;
        }
    }
    return edited;
}

template <class Owner>
void verify_point(const Owner& owner, const ExpectedEdits& edited, std::int64_t churn) {
    const auto rows = static_cast<std::int64_t>(edited[0].size());
    constexpr std::int64_t window = 10'000;
    for (std::size_t table = 0; table < kNames.size(); ++table) {
        const auto name = std::string(kNames[table]);
        const auto start = table == 0 ? 1 : churn + 1;
        const auto end = table == 0 ? rows + churn : rows;
        require(take(owner.query("SELECT COUNT(*) FROM " + name)).rows.at(0).values.at(0) ==
                    Value{end - start + 1},
                "point workload result count differs");
        for (auto low = start; low <= end; low += window) {
            const auto upper = std::min(low + window - 1, end);
            const auto sql = "SELECT id,v1,v2 FROM " + name +
                             " WHERE id >= " + std::to_string(point_cell(low, 0)) +
                             " AND id <= " + std::to_string(point_cell(upper, 0)) + " ORDER BY id";
            const auto result = take(owner.query(sql));
            require(result.columns == std::vector<std::string>{"id", "v1", "v2"} &&
                        std::cmp_equal(result.rows.size(), upper - low + 1),
                    "point workload result extent differs");
            for (std::size_t row = 0; row < result.rows.size(); ++row) {
                const auto key = low + static_cast<std::int64_t>(row);
                const auto step = static_cast<std::int64_t>(key <= rows &&
                                                            edited[table][static_cast<std::size_t>(key - 1)]);
                const std::array<Value, 3> wanted{point_cell(key, 0), point_cell(key, 1) + step,
                                                  point_cell(key, 2) - step};
                require(std::ranges::equal(result.rows[row].values, wanted),
                        "point workload all-cell oracle differs");
            }
        }
    }
}

[[nodiscard]] std::uint64_t generation(const std::filesystem::path& path) {
    const auto file = take(storage::paged::File::open(path));
    return take(file->anchor()).generation;
}

[[nodiscard]] std::filesystem::path wal_name(const std::filesystem::path& path, Mode mode) {
    return path.string() + (mode.external ? "-wal" : ".wal");
}

struct Sample {
    std::int64_t prepare_ns = 0;
    std::int64_t commit_ns = 0;
    std::int64_t submission_ns = 0;
    std::int64_t operation_ns = 0;
    std::size_t conflicts = 0;
};

/// A native client has one private staged writer and joins a simultaneous
/// commit wave.
class NativeClient {
  public:
    NativeClient(const Database& owner, std::mutex& retry_gate) noexcept
        : owner_(owner), retry_gate_(retry_gate) {}

    void prepare(Edit edit, Sample& sample) {
        const auto started = Clock::now();
        stage(edit);
        sample.prepare_ns = elapsed(started);
    }

    void submit(Edit, Sample& sample) {
        const auto started = Clock::now();
        auto outcome = pending_->commit();
        pending_.reset();
        sample.commit_ns = elapsed(started);
        if (!outcome) {
            require(outcome.error().code == ErrorCode::conflict, "unexpected native commit outcome");
            ++sample.conflicts;
        }
    }

    void retry(Edit edit, Sample& sample) {
        if (sample.conflicts == 0) {
            return;
        }
        const auto started = Clock::now();
        std::scoped_lock lock(retry_gate_);
        stage(edit);
        take(pending_->commit());
        pending_.reset();
        sample.commit_ns += elapsed(started);
    }

  private:
    void stage(Edit edit) {
        pending_.emplace(take(owner_.begin_transaction()));
        const std::array<Value, 2> parameters{edit.key, edit.key + 5};
        require(take(pending_->execute(kUpdates[edit.table], parameters)).affected_rows == 3,
                "native writer affected count differs");
    }

    const Database& owner_;
    std::mutex& retry_gate_;
    std::optional<Transaction> pending_;
};

/// A reference client submits under its own durable connection. The reference
/// permits one writer at a time, so a client-side writer gate avoids retries
/// while another staged writer holds that authority. Its wait is measured
/// inside prepare and submission latency.
class ExternalClient {
  public:
    ExternalClient(const std::filesystem::path& path, std::mutex& writer)
        : owner_(open_locked(path, writer)), writer_(writer) {}

    void prepare(Edit, Sample&) const noexcept {}

    void retry(Edit, Sample&) const noexcept {}

    void submit(Edit edit, Sample& sample) {
        const auto started = Clock::now();
        std::scoped_lock lock(writer_);
        take(owner_->execute("BEGIN"));
        try {
            const std::array<Value, 2> parameters{edit.key, edit.key + 5};
            take(owner_->execute(kUpdates[edit.table], parameters));
            require(owner_->changes() == 3, "reference writer affected count differs");
            sample.prepare_ns = elapsed(started);
            const auto commit_at = Clock::now();
            take(owner_->execute("COMMIT"));
            sample.commit_ns = elapsed(commit_at);
        } catch (...) {
            if (auto rolled_back = owner_->execute("ROLLBACK"); !rolled_back) {
                owner_.reset();
            }
            throw;
        }
    }

  private:
    [[nodiscard]] static Reference open_locked(const std::filesystem::path& path, std::mutex& writer) {
        std::scoped_lock lock(writer);
        return open_reference(path);
    }

    std::optional<Reference> owner_;
    std::mutex& writer_;
};

struct TimedWork {
    std::vector<Sample> samples;
    bench::BenchmarkProcessMetrics before;
    bench::BenchmarkProcessMetrics after;
    std::int64_t total_ns = 0;
    std::int64_t checkpoint_ns = 0;
    std::int64_t acknowledgement_ns = 0;
    std::vector<std::int64_t> churn_samples;
    std::uintmax_t wal_before = 0;
};

/// All started clients reach the same round barriers even after an unexpected
/// failure. The separate release latch admits the complete cohort before the
/// measured interval starts.
template <class MakeClient, class Checkpoint, class Churn>
[[nodiscard]] TimedWork
measure_writers(const MakeClient& make_client, const Checkpoint& checkpoint, const std::filesystem::path& wal,
                std::int64_t rows, std::size_t operations, std::size_t participants, const Churn& churn) {
    using Client = std::invoke_result_t<const MakeClient&>;
    std::vector<Sample> samples(operations);
    std::vector<std::int64_t> churn_samples(operations / participants);
    std::vector<std::exception_ptr> errors(participants);
    std::latch ready(static_cast<std::ptrdiff_t>(participants));
    std::latch released(1);
    std::barrier round(static_cast<std::ptrdiff_t>(participants));
    bool abandoned = false; // Written before releasing the latch; read only after acquisition.
    std::vector<std::jthread> workers;
    workers.reserve(participants);
    try {
        for (std::size_t index = 0; index < participants; ++index) {
            workers.emplace_back([&, index] {
                std::optional<Client> client;
                try {
                    client.emplace(make_client());
                } catch (...) {
                    errors[index] = std::current_exception();
                }
                ready.count_down();
                released.wait();
                if (abandoned) {
                    return;
                }
                for (std::size_t operation = index; operation < operations; operation += participants) {
                    auto& sample = samples[operation];
                    const auto edit = edit_at(operation, rows);
                    round.arrive_and_wait();
                    const auto started = Clock::now();
                    if (!errors[index]) {
                        try {
                            client->prepare(edit, sample);
                        } catch (...) {
                            errors[index] = std::current_exception();
                        }
                    }
                    round.arrive_and_wait();
                    if (index == 0 && !errors[index]) {
                        try {
                            const auto mutation_at = Clock::now();
                            churn(operation / participants);
                            churn_samples[operation / participants] = elapsed(mutation_at);
                        } catch (...) {
                            errors[index] = std::current_exception();
                        }
                    }
                    round.arrive_and_wait();
                    const auto submitted = Clock::now();
                    if (!errors[index]) {
                        try {
                            client->submit(edit, sample);
                        } catch (...) {
                            errors[index] = std::current_exception();
                        }
                    }
                    round.arrive_and_wait();
                    if (!errors[index]) {
                        try {
                            client->retry(edit, sample);
                            sample.submission_ns = elapsed(submitted);
                            sample.operation_ns = elapsed(started);
                        } catch (...) {
                            errors[index] = std::current_exception();
                        }
                    }
                    round.arrive_and_wait();
                }
            });
        }
    } catch (...) {
        abandoned = true;
        released.count_down();
        throw;
    }
    bench::BenchmarkProcessMetrics before;
    try {
        ready.wait();
        for (const auto& error : errors) {
            if (error) {
                std::rethrow_exception(error);
            }
        }
        before = take(bench::capture_metrics());
    } catch (...) {
        abandoned = true;
        released.count_down();
        throw;
    }
    const auto started = Clock::now();
    released.count_down();
    for (auto& worker : workers) {
        worker.join();
    }
    for (const auto& error : errors) {
        if (error) {
            std::rethrow_exception(error);
        }
    }
    const auto acknowledgement = elapsed(started);
    const auto wal_before = std::filesystem::file_size(wal);
    const auto checkpoint_at = Clock::now();
    checkpoint();
    const auto checkpoint_ns = elapsed(checkpoint_at);
    const auto total = elapsed(started);
    const auto after = take(bench::capture_metrics());
    require(std::filesystem::file_size(wal) == 0, "point checkpoint left retained bytes");
    return {std::move(samples),       before,    after, total, checkpoint_ns, acknowledgement,
            std::move(churn_samples), wal_before};
}

void emit_samples(std::span<const Sample> samples, std::int64_t Sample::* member) {
    std::cout << '[';
    bool first = true;
    for (const auto& sample : samples) {
        if (!first) {
            std::cout << ',';
        }
        first = false;
        std::cout << sample.*member;
    }
    std::cout << ']';
}

void emit_point(Mode mode, std::int64_t rows, std::size_t operations, std::size_t participants,
                const TimedWork& timed, std::int64_t reopen_ns, bool stale,
                std::optional<std::uint64_t> before_generation, std::optional<std::uint64_t> after_generation,
                std::uintmax_t main_bytes) {
    std::size_t conflicts = 0;
    for (const auto& sample : timed.samples) {
        conflicts += sample.conflicts;
    }
    std::cout << "{\"mode\":\"" << mode.name << "\",\"rows\":" << rows << ",\"operations\":" << operations
              << ",\"participants\":" << participants << ",\"stale\":" << (stale ? "true" : "false")
              << ",\"conflicts\":" << conflicts << ",\"prepare_samples_ns\":";
    emit_samples(timed.samples, &Sample::prepare_ns);
    std::cout << ",\"commit_samples_ns\":";
    emit_samples(timed.samples, &Sample::commit_ns);
    std::cout << ",\"submission_samples_ns\":";
    emit_samples(timed.samples, &Sample::submission_ns);
    std::cout << ",\"operation_samples_ns\":";
    emit_samples(timed.samples, &Sample::operation_ns);
    std::cout << ",\"membership_samples_ns\":[";
    for (std::size_t index = 0; index < timed.churn_samples.size(); ++index) {
        if (index != 0) {
            std::cout << ',';
        }
        std::cout << timed.churn_samples[index];
    }
    std::cout << "],\"acknowledgement_ns\":" << timed.acknowledgement_ns;
    std::cout << ",\"total_ns\":" << timed.total_ns << ",\"checkpoint_ns\":" << timed.checkpoint_ns
              << ",\"reopen_ns\":" << reopen_ns << ",\"wal_before_checkpoint_bytes\":" << timed.wal_before
              << ",\"main_bytes\":" << main_bytes << ",\"generation_before\":";
    if (before_generation) {
        std::cout << *before_generation;
    } else {
        std::cout << "null";
    }
    std::cout << ",\"generation_after\":";
    if (after_generation) {
        std::cout << *after_generation;
    } else {
        std::cout << "null";
    }
    std::cout << ",\"process_metrics\":";
    take(bench::write_process_metrics(std::cout, timed.before, timed.after, timed.total_ns));
    std::cout << ",\"oracle\":\"verified\"}\n";
}

void run_point(const std::filesystem::path& path, Mode mode, std::int64_t rows, std::size_t operations,
               std::size_t participants, bool stale) {
    require(rows / 6 >= static_cast<std::int64_t>(operations) && operations % participants == 0,
            "point workload needs unique identities and complete rounds");
    const auto edited = expected_edits(rows, operations);
    const auto churn = stale ? static_cast<std::int64_t>(operations / participants) : 0;
    const auto wal = wal_name(path, mode);
    if (mode.external) {
        seed_point<ExternalSession>(path, rows);
        const auto timed = [&] {
            auto control = open_reference(path);
            std::mutex writer;
            const auto mutate = [&](std::size_t round) {
                if (stale) {
                    const auto key = rows + static_cast<std::int64_t>(round) + 1;
                    const std::array<Value, 3> values{point_cell(key, 0), point_cell(key, 1),
                                                      point_cell(key, 2)};
                    const std::array<Value, 1> removed{point_cell(static_cast<std::int64_t>(round) + 1, 0)};
                    take(control.execute("INSERT INTO sample_a VALUES (?, ?, ?)", values));
                    require(control.changes() == 1, "reference inserted membership differs");
                    take(control.execute("DELETE FROM sample_b WHERE id=?", removed));
                    require(control.changes() == 1, "reference erased membership differs");
                }
            };
            auto result = measure_writers([&] { return ExternalClient(path, writer); },
                                          [&] { take(control.checkpoint()); }, wal, rows, operations,
                                          participants, mutate);
            verify_point(control, edited, churn);
            return result;
        }();
        const auto reopened_at = Clock::now();
        const auto reopened = open_reference(path);
        const auto reopen_ns = elapsed(reopened_at);
        verify_point(reopened, edited, churn);
        emit_point(mode, rows, operations, participants, timed, reopen_ns, stale, {}, {},
                   std::filesystem::file_size(path));
        return;
    }
    seed_point<NativeSession>(path, rows);
    const auto before_generation = generation(path);
    const auto timed = [&] {
        const auto owner = open_native(path, mode);
        const auto mutate = [&](std::size_t round) {
            if (stale) {
                const auto key = rows + static_cast<std::int64_t>(round) + 1;
                require(take(owner.execute("INSERT INTO sample_a VALUES (?, ?, ?)", point_cell(key, 0),
                                           point_cell(key, 1), point_cell(key, 2)))
                                .affected_rows == 1,
                        "native inserted membership differs");
                require(take(owner.execute("DELETE FROM sample_b WHERE id=?",
                                           point_cell(static_cast<std::int64_t>(round) + 1, 0)))
                                .affected_rows == 1,
                        "native erased membership differs");
            }
        };
        std::mutex retry_gate;
        auto result =
            measure_writers([&] { return NativeClient(owner, retry_gate); },
                            [&] { take(owner.checkpoint()); }, wal, rows, operations, participants, mutate);
        verify_point(owner, edited, churn);
        return result;
    }();
    const auto reopened_at = Clock::now();
    std::int64_t reopen_ns = 0;
    {
        const auto reopened = open_native(path, mode);
        reopen_ns = elapsed(reopened_at);
        verify_point(reopened, edited, churn);
    }
    const auto after_generation = generation(path);
    const auto membership_commits = 2 * static_cast<std::uint64_t>(churn);
    require(after_generation > before_generation &&
                after_generation - before_generation <= operations + membership_commits &&
                after_generation - before_generation >= operations / participants + membership_commits,
            "actual committed generation count differs from the admitted commit "
            "cohort");
    if (!mode.group || participants == 1) {
        require(after_generation - before_generation == operations + membership_commits,
                "ordinary or singleton commits must each publish one generation");
    }
    emit_point(mode, rows, operations, participants, timed, reopen_ns, stale, before_generation,
               after_generation, std::filesystem::file_size(path));
}

void require_fresh(const std::filesystem::path& path) {
    require(!path.empty() && !path.parent_path().empty() && std::filesystem::is_directory(path.parent_path()),
            "probe requires an existing private parent directory");
    for (const auto& candidate :
         std::array{path.string(), path.string() + ".wal", path.string() + ".lock", path.string() + "-wal",
                    path.string() + "-shm", path.string() + "-journal"}) {
        require(std::filesystem::symlink_status(candidate).type() == std::filesystem::file_type::not_found,
                "probe requires fresh fixture names");
    }
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 7, "usage: bounded_predicate_probe MODE ROWS OPERATIONS "
                       "PARTICIPANTS steady|stale FILE");
    const auto mode = mode_at(argv[1]);
    const auto rows = positive(argv[2], kMaxPointRows);
    const auto operations = static_cast<std::size_t>(positive(argv[3], kMaxOperations));
    const auto participants = static_cast<std::size_t>(positive(argv[4], 8));
    require(participants == 1 || participants == 8, "point fixture requires 1 or 8 clients");
    const std::string_view membership(argv[5]);
    require(membership == "steady" || membership == "stale", "invalid membership mode");
    const std::filesystem::path path(argv[6]);
    require_fresh(path);
    run_point(path, mode, rows, operations, participants, membership == "stale");
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
