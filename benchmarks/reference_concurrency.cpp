// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_child_process.hpp"
#include "reference_measurement.hpp"
#include "reference_scale_sql.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <latch>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {
using glifistore::Database;
using glifistore::Error;
using glifistore::ErrorCode;
using glifistore::QueryResult;
using glifistore::Result;
using glifistore::Transaction;
using glifistore::Value;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;
using Ns = std::chrono::nanoseconds;
constexpr std::int64_t kMaxRows = 100'000;
constexpr std::int64_t kMaxAttempts = 10'000;
constexpr std::int64_t kMaxMixedAttempts = 128;
constexpr std::int64_t kBatch = 32;
constexpr std::string_view kNativeCheckpointContract = "explicit-checkpoint-v1";
constexpr std::string_view kSchema = "CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL, "
                                     "v1 BIGINT NOT NULL, v2 BIGINT NOT NULL)";
constexpr std::string_view kPoint = "SELECT id,v1,v2 FROM sample WHERE id=?";
constexpr std::string_view kUpdate = "UPDATE sample SET v1=?,v2=? WHERE id=?";
static_assert(Clock::is_steady);

struct Options {
    std::string_view engine;
    std::string_view workload;
    std::int64_t rows;
    std::int64_t operations;
    std::size_t participants;
    std::string prefix;
    bool child = false;

    [[nodiscard]] bool reference() const noexcept {
        return engine == "reference";
    }

    [[nodiscard]] bool mixed() const noexcept {
        return workload == "mixed";
    }

    [[nodiscard]] bool recovery() const noexcept {
        return workload == "recovery";
    }

    [[nodiscard]] std::string path() const {
        return prefix + (reference() ? ".reference.db" : ".gsdb");
    }

    [[nodiscard]] std::string wal() const {
        return path() + (reference() ? "-wal" : ".wal");
    }
};

// Probe setup and verification failures abort the observation at main's checked
// process boundary. SQL and concurrent attempt outcomes retain their Result.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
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

std::int64_t number(std::string_view text, std::int64_t minimum, std::int64_t maximum) {
    std::int64_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && value >= minimum &&
                value <= maximum,
            "benchmark dimension outside admitted bounds");
    return value;
}

Options parse(int argc, char** argv) {
    require(argc == 7 || argc == 8,
            "expected engine workload rows operations-per-client participants fresh-prefix");
    Options result{argv[1],
                   argv[2],
                   number(argv[3], 64, kMaxRows),
                   number(argv[4], 1, kMaxAttempts),
                   static_cast<std::size_t>(number(argv[5], 1, 8)),
                   argv[6],
                   argc == 8};
    require(result.engine == "delta" || result.engine == "consolidated" || result.reference(),
            "unknown concurrent benchmark engine");
    require(result.workload == "read" || result.mixed() || result.recovery(),
            "unknown concurrent benchmark workload");
    require(result.participants == 1 || result.participants == 2 || result.participants == 4 ||
                result.participants == 8,
            "client participants must be 1, 2, 4 or 8");
    require(!result.mixed() || (result.participants >= 2 && result.operations <= kMaxMixedAttempts),
            "mixed profile requires 2, 4 or 8 clients and at most 128 attempts per client");
    require(!result.recovery() || (result.participants == 1 && result.operations == 1),
            "recovery profile requires exactly one participant and one attempt");
    require(!result.child || (result.recovery() && std::string_view(argv[7]) == "--child"),
            "unknown task option");
    require(!result.prefix.empty(), "fixture prefix must be nonempty");
    return result;
}

void require_fresh(const Options& options) {
    const auto path = options.path();
    const std::filesystem::path parent = std::filesystem::path(path).parent_path();
    require(!parent.empty() && std::filesystem::is_directory(parent),
            "fixture needs an existing private parent directory");
    for (const auto& file :
         std::array{path, path + ".wal", path + ".lock", path + "-wal", path + "-shm", path + "-journal"}) {
        require(std::filesystem::symlink_status(file).type() == std::filesystem::file_type::not_found,
                "benchmark needs fresh fixture names");
    }
}

std::uintmax_t extent(const std::string& path) {
    const auto status = std::filesystem::symlink_status(path);
    if (status.type() == std::filesystem::file_type::not_found) {
        return 0;
    }
    require(status.type() == std::filesystem::file_type::regular, "fixture member is not a regular file");
    return std::filesystem::file_size(path);
}

std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<Ns>(Clock::now() - start).count();
}

std::int64_t original_v1(std::int64_t id) {
    return id == 1 ? 0 : id % 997 - 498;
}

std::int64_t original_v2(std::int64_t id) {
    return id == 1 ? 0 : id % 8;
}

std::int64_t integer(const glifistore::Row& row, std::size_t index) {
    return take(row.get<std::int64_t>(index)).get();
}

std::int64_t verify_row(const glifistore::Row& row, std::int64_t id, std::int64_t max_sequence) {
    require(row.values.size() == 3 && integer(row, 0) == id, "unexpected row identity or shape");
    const auto v1 = integer(row, 1);
    const auto v2 = integer(row, 2);
    if (id == 1) {
        require(v1 >= 0 && v1 <= max_sequence && v2 == -v1, "inconsistent committed sequence");
        return v1;
    }
    require(v1 == original_v1(id) && v2 == original_v2(id), "immutable fixture row changed");
    return 0;
}

std::int64_t verify_point(const QueryResult& result, std::int64_t id, std::int64_t max_sequence) {
    require(result.columns.size() == 3 && result.rows.size() == 1, "point result shape mismatch");
    return verify_row(result.rows.front(), id, max_sequence);
}

template <class Owner>
concept QueryOwner =
    std::same_as<Owner, Database> || std::same_as<Owner, Reference> || std::same_as<Owner, Transaction>;

template <QueryOwner Owner> [[nodiscard]] Result<QueryResult> point(Owner& owner, std::int64_t id) {
    const std::array<Value, 1> args{Value{id}};
    return owner.query(kPoint, args);
}

template <QueryOwner Owner> void verify_final(Owner& owner, const Options& options, std::int64_t sequence) {
    const auto count = take(owner.query("SELECT COUNT(*) FROM sample"));
    require(count.columns.size() == 1 && count.rows.size() == 1 && count.rows.front().values.size() == 1 &&
                integer(count.rows.front(), 0) == options.rows,
            "final count differs from fixture");
    require(verify_point(take(point(owner, 1)), 1, sequence) == sequence, "final sequence mismatch");
}

std::string insert_sql(std::int64_t rows) {
    std::string sql = "INSERT INTO sample VALUES ";
    for (std::int64_t index = 0; index < rows; ++index) {
        if (index != 0) {
            sql += ',';
        }
        sql += "(?,?,?)";
    }
    return sql;
}

template <class Owner>
    requires std::same_as<Owner, Transaction> || std::same_as<Owner, Reference>
void fixture_rows(Owner& owner, std::int64_t rows) {
    const auto full_sql = insert_sql(kBatch);
    std::vector<Value> args;
    args.reserve(static_cast<std::size_t>(kBatch * 3));
    for (std::int64_t offset = 0; offset < rows;) {
        const auto batch = std::min(kBatch, rows - offset);
        args.clear();
        for (auto index = offset; index < offset + batch; ++index) {
            const auto id = index + 1;
            args.emplace_back(id);
            args.emplace_back(original_v1(id));
            args.emplace_back(original_v2(id));
        }
        const auto sql = batch == kBatch ? std::string{} : insert_sql(batch);
        if constexpr (std::same_as<Owner, Transaction>) {
            const auto inserted = take(owner.execute(batch == kBatch ? full_sql : sql, args));
            require(std::cmp_equal(inserted.affected_rows, batch), "native fixture insert count mismatch");
        } else {
            take(owner.execute(batch == kBatch ? full_sql : sql, args));
            require(owner.changes() == batch, "reference fixture insert count mismatch");
        }
        offset += batch;
    }
}

Database native_fixture(const Options& options) {
    auto owner = take(Database::open(options.path()));
    auto transaction = take(owner.begin_transaction());
    const auto created = take(transaction.execute(kSchema));
    require(created.affected_rows == 0, "native DDL unexpectedly affected rows");
    fixture_rows(transaction, options.rows);
    take(transaction.commit());
    if (options.engine == "consolidated") {
        take(owner.consolidate());
    }
    take(owner.checkpoint());
    verify_final(owner, options, 0);
    return owner;
}

Reference reference_fixture(const Options& options) {
    auto owner = take(Reference::open(options.path(), true));
    take(owner.execute("BEGIN"));
    take(owner.execute(kSchema));
    fixture_rows(owner, options.rows);
    take(owner.execute("COMMIT"));
    take(owner.checkpoint());
    verify_final(owner, options, 0);
    return owner;
}

std::array<Value, 3> update_args(std::int64_t step) {
    return {Value{step}, Value{-step}, Value{std::int64_t{1}}};
}

[[nodiscard]] Result<void> stage_update(Transaction& transaction, std::int64_t step) {
    const auto args = update_args(step);
    auto result = transaction.execute(kUpdate, args);
    if (!result) {
        return std::unexpected(std::move(result.error()));
    }
    if (result->affected_rows != 1) {
        return std::unexpected(Error{ErrorCode::execution, "native writer affected count mismatch"});
    }
    return {};
}

[[nodiscard]] Result<void> stage_update(Reference& owner, std::int64_t step) {
    const auto args = update_args(step);
    auto result = owner.execute(kUpdate, args);
    if (!result) {
        return result;
    }
    if (owner.changes() != 1) {
        return std::unexpected(Error{ErrorCode::execution, "reference writer affected count mismatch"});
    }
    return {};
}

[[nodiscard]] Result<void> write_step(Database& owner, std::int64_t step) {
    auto transaction = owner.begin_transaction();
    if (!transaction) {
        return std::unexpected(std::move(transaction.error()));
    }
    auto staged = stage_update(*transaction, step);
    if (!staged) {
        return staged; // destruction releases any private state
    }
    return transaction->commit();
}

[[nodiscard]] Result<void> reference_busy_rollback(Reference& owner, Result<void> failure) {
    // A busy statement/commit leaves the explicit transaction active. A rollback
    // must succeed before a rejected operation may be admitted as a busy sample.
    if (!failure && failure.error().code == ErrorCode::busy) {
        auto rollback = owner.execute("ROLLBACK");
        if (!rollback) {
            return std::unexpected(Error{ErrorCode::execution, "reference busy rollback failed"});
        }
    }
    return failure;
}

[[nodiscard]] Result<void> write_step(Reference& owner, std::int64_t step) {
    auto begun = owner.execute("BEGIN");
    if (!begun) {
        return begun;
    }
    auto staged = stage_update(owner, step);
    if (!staged) {
        return reference_busy_rollback(owner, std::move(staged));
    }
    auto committed = owner.execute("COMMIT");
    if (!committed) {
        return reference_busy_rollback(owner, std::move(committed));
    }
    return {};
}

struct ClientReport {
    std::vector<std::int64_t> read_samples;
    std::vector<std::int64_t> write_samples;
    std::vector<std::int64_t> read_busy_samples;
    std::vector<std::int64_t> write_busy_samples;
    std::vector<std::int64_t> observations;
    std::vector<std::int64_t> writes;
    std::exception_ptr error;
};

template <QueryOwner Owner>
void read_client(Owner& owner, const Options& options, std::size_t client,
                 const std::atomic<std::int64_t>& acknowledged, ClientReport& report) {
    auto previous = std::int64_t{0};
    const auto client_index = static_cast<std::int64_t>(client);
    for (std::int64_t attempt = 0; attempt < options.operations; ++attempt) {
        // Both profiles use fixed-key and varying-key point reads. All client
        // and attempt coordinates have already crossed the argument guards.
        const auto id = attempt % 2 == 0 ? 1 : 2 + (attempt * 17 + client_index * 31) % (options.rows - 1);
        const auto floor = acknowledged.load(std::memory_order_acquire);
        const auto start = Clock::now();
        auto result = point(owner, id);
        const auto ns = elapsed(start);
        if (!result && result.error().code == ErrorCode::busy) {
            report.read_busy_samples.push_back(ns);
            continue;
        }
        const auto sequence =
            verify_point(take(std::move(result)), id, options.mixed() ? options.operations : 0);
        if (id == 1) {
            require(sequence >= previous && sequence >= floor, "reader observed an earlier sequence");
            previous = sequence;
            report.observations.push_back(sequence);
        }
        report.read_samples.push_back(ns);
    }
}

template <class Owner>
    requires std::same_as<Owner, Database> || std::same_as<Owner, Reference>
void write_client(Owner& owner, const Options& options, std::atomic<std::int64_t>& acknowledged,
                  ClientReport& report) {
    for (std::int64_t attempt = 1; attempt <= options.operations; ++attempt) {
        const auto start = Clock::now();
        auto result = write_step(owner, attempt);
        const auto ns = elapsed(start);
        if (!result && result.error().code == ErrorCode::busy) {
            report.write_busy_samples.push_back(ns);
            continue;
        }
        take(std::move(result));
        report.writes.push_back(attempt);
        acknowledged.store(attempt, std::memory_order_release);
        report.write_samples.push_back(ns);
    }
}

struct ParallelRun {
    std::vector<ClientReport> clients;
    std::int64_t wall_ns = 0;
    std::int64_t sequence = 0;
    bool acknowledgment_lock_free = false;
    glifistore::platform::BenchmarkProcessMetrics before;
    glifistore::platform::BenchmarkProcessMetrics after;
};

template <class Owner>
    requires std::same_as<Owner, Database> || std::same_as<Owner, Reference>
ParallelRun parallel_run(std::span<Owner* const> owners, const Options& options) {
    require(owners.size() == options.participants, "client ownership mismatch");
    ParallelRun run;
    run.clients.resize(owners.size());
    const auto attempts = static_cast<std::size_t>(options.operations);
    for (auto& client : run.clients) {
        client.read_samples.reserve(attempts);
        client.write_samples.reserve(attempts);
        client.read_busy_samples.reserve(attempts);
        client.write_busy_samples.reserve(attempts);
        client.observations.reserve(attempts);
        client.writes.reserve(attempts);
    }
    std::latch ready(static_cast<std::ptrdiff_t>(owners.size()));
    std::latch start(1);
    std::atomic<std::int64_t> acknowledged{0};
    run.acknowledgment_lock_free = acknowledged.is_lock_free();
    bool cancelled = false;
    std::vector<std::jthread> workers;
    workers.reserve(owners.size());
    try {
        for (std::size_t index = 0; index < owners.size(); ++index) {
            workers.emplace_back([&, index] {
                ready.count_down();
                start.wait();
                if (cancelled) {
                    return;
                }
                auto& report = run.clients[index];
                try {
                    if (options.mixed() && index == 0) {
                        write_client(*owners[index], options, acknowledged, report);
                    } else {
                        read_client(*owners[index], options, index, acknowledged, report);
                    }
                } catch (...) {
                    report.error = std::current_exception();
                }
            });
        }
        ready.wait();
        run.before = take(glifistore::bench::capture_metrics());
    } catch (...) {
        // The start latch orders the cancellation publication before all workers
        // inspect it; the owning vector joins them during exception unwinding.
        cancelled = true;
        start.count_down();
        throw;
    }
    const auto started = Clock::now();
    start.count_down();
    for (auto& worker : workers) {
        worker.join();
    }
    run.wall_ns = elapsed(started);
    run.after = take(glifistore::bench::capture_metrics());
    run.sequence = acknowledged.load(std::memory_order_acquire);
    for (const auto& client : run.clients) {
        if (client.error) {
            std::rethrow_exception(client.error);
        }
        require(client.read_samples.size() + client.write_samples.size() + client.read_busy_samples.size() +
                        client.write_busy_samples.size() ==
                    attempts,
                "client attempt count mismatch");
    }
    const auto& writes = run.clients.front().writes;
    require(writes.empty() ? run.sequence == 0 : writes.back() == run.sequence,
            "writer acknowledgment mismatch");
    for (const auto& client : run.clients) {
        for (const auto sequence : client.observations) {
            require(sequence == 0 || std::ranges::binary_search(writes, sequence),
                    "reader observed an uncommitted sequence");
        }
    }
    return run;
}

void write_samples(std::string_view name, const ParallelRun& run,
                   std::vector<std::int64_t> ClientReport::* member) {
    std::cout << ",\"" << name << "\":[";
    bool first = true;
    for (const auto& client : run.clients) {
        for (const auto ns : client.*member) {
            if (!first) {
                std::cout << ',';
            }
            first = false;
            std::cout << ns;
        }
    }
    std::cout << ']';
}

std::size_t sample_count(const ParallelRun& run, std::vector<std::int64_t> ClientReport::* member) {
    std::size_t count = 0;
    for (const auto& client : run.clients) {
        count += (client.*member).size();
    }
    return count;
}

void print_base(const Options& options, std::int64_t setup_ns, std::int64_t wall_ns,
                std::int64_t checkpoint_ns) {
    std::cout << "{\"engine\":\"" << options.engine << "\",\"workload\":\"" << options.workload
              << "\",\"rows\":" << options.rows << ",\"operations_per_client\":" << options.operations
              << ",\"participants\":" << options.participants << ",\"status\":\"ok\",\"oracle\":\"verified\""
              << ",\"setup_ns\":" << setup_ns << ",\"wall_ns\":" << wall_ns
              << ",\"checkpoint_ns\":" << checkpoint_ns << ",\"main_bytes\":" << extent(options.path())
              << ",\"wal_bytes\":" << extent(options.wal());
    if (!options.reference()) {
        std::cout << ",\"native_checkpoint_contract\":\"" << kNativeCheckpointContract << '"';
    }
}

void print_parallel(const Options& options, const ParallelRun& run, std::int64_t setup_ns,
                    std::int64_t checkpoint_ns) {
    print_base(options, setup_ns, run.wall_ns, checkpoint_ns);
    std::cout << ",\"completed_reads\":" << sample_count(run, &ClientReport::read_samples)
              << ",\"completed_writes\":" << sample_count(run, &ClientReport::write_samples)
              << ",\"read_busy\":" << sample_count(run, &ClientReport::read_busy_samples)
              << ",\"write_busy\":" << sample_count(run, &ClientReport::write_busy_samples)
              << ",\"last_sequence\":" << run.sequence
              << ",\"acknowledgment_lock_free\":" << (run.acknowledgment_lock_free ? "true" : "false")
              << ",\"peak_rss_bytes\":" << run.after.memory.peak_bytes;
    write_samples("read_samples_ns", run, &ClientReport::read_samples);
    write_samples("write_samples_ns", run, &ClientReport::write_samples);
    write_samples("read_busy_samples_ns", run, &ClientReport::read_busy_samples);
    write_samples("write_busy_samples_ns", run, &ClientReport::write_busy_samples);
    std::cout << ",\"process_metrics\":";
    take(glifistore::bench::write_process_metrics(std::cout, run.before, run.after, run.wall_ns));
    std::cout << "}\n";
}

void run_clients(const Options& options) {
    const auto setup = Clock::now();
    if (options.reference()) {
        std::vector<Reference> connections;
        connections.reserve(options.participants);
        connections.push_back(reference_fixture(options));
        for (std::size_t index = 1; index < options.participants; ++index) {
            connections.push_back(take(Reference::open(options.path(), true)));
        }
        std::vector<Reference*> owners;
        owners.reserve(options.participants);
        for (auto& connection : connections) {
            owners.push_back(&connection);
        }
        const auto setup_ns = elapsed(setup);
        const auto run = parallel_run<Reference>(owners, options);
        verify_final(connections.front(), options, run.sequence);
        const auto checkpoint = Clock::now();
        take(connections.front().checkpoint());
        const auto checkpoint_ns = elapsed(checkpoint);
        print_parallel(options, run, setup_ns, checkpoint_ns);
    } else {
        auto owner = native_fixture(options);
        const std::vector<Database*> owners(options.participants, &owner);
        const auto setup_ns = elapsed(setup);
        const auto run = parallel_run<Database>(owners, options);
        verify_final(owner, options, run.sequence);
        const auto checkpoint = Clock::now();
        take(owner.checkpoint());
        const auto checkpoint_ns = elapsed(checkpoint);
        print_parallel(options, run, setup_ns, checkpoint_ns);
    }
}

void recovery_child(const Options& options) {
    // Child creates its own fresh fixture, so the internal mode cannot open a
    // caller's existing database under the benchmark's fixture authority.
    if (options.reference()) {
        auto owner = reference_fixture(options);
        take(write_step(owner, 1));
        take(owner.execute("BEGIN"));
        take(stage_update(owner, 2));
        require(verify_point(take(point(owner, 1)), 1, 2) == 2, "private recovery tuple mismatch");
        // Intentionally skip the orderly close/rollback and reference checkpoint.
        take(glifistore::platform::benchmark_process_loss_stop());
        return;
    }
    auto owner = native_fixture(options);
    take(write_step(owner, 1));
    auto transaction = take(owner.begin_transaction());
    take(stage_update(transaction, 2));
    require(verify_point(take(point(transaction, 1)), 1, 2) == 2, "private recovery tuple mismatch");
    take(glifistore::platform::benchmark_process_loss_stop());
}

template <QueryOwner Owner> void verify_recovery(Owner& owner, const Options& options) {
    const auto actual = take(owner.query("SELECT id,v1,v2 FROM sample ORDER BY id"));
    require(actual.columns.size() == 3 && std::cmp_equal(actual.rows.size(), options.rows),
            "recovered full fixture row count or width mismatch");
    for (std::size_t index = 0; index < actual.rows.size(); ++index) {
        // The count guard above proves the row coordinate fits the admitted bound.
        const auto id = static_cast<std::int64_t>(index) + 1;
        const auto observed = verify_row(actual.rows[index], id, 1);
        require(id != 1 || observed == 1, "acknowledged committed tuple did not survive process loss");
    }
}

void recovery(const Options& options, std::string_view executable) {
    require(std::filesystem::path(executable).is_absolute(), "recovery executable path must be absolute");
    std::array<std::string, 8> child{std::string(executable),
                                     std::string(options.engine),
                                     "recovery",
                                     std::to_string(options.rows),
                                     "1",
                                     "1",
                                     options.prefix,
                                     "--child"};
    const auto setup = Clock::now();
    take(glifistore::platform::benchmark_interrupt_child_process(child));
    const auto child_ns = elapsed(setup);
    const auto wal_before = extent(options.wal());
    const auto main_before = extent(options.path());
    require(main_before > 0, "child did not leave a main file");
    const auto before = take(glifistore::bench::capture_metrics());
    const auto started = Clock::now();
    std::int64_t reopen_ns = 0;
    std::int64_t verify_ns = 0;
    std::int64_t checkpoint_ns = 0;
    if (options.reference()) {
        require(wal_before > 0, "reference child did not leave its uncheckpointed WAL");
        auto owner = take(Reference::open(options.path(), true));
        reopen_ns = elapsed(started);
        const auto verify = Clock::now();
        verify_recovery(owner, options);
        verify_ns = elapsed(verify);
        const auto checkpoint = Clock::now();
        take(owner.checkpoint());
        checkpoint_ns = elapsed(checkpoint);
    } else {
        auto owner = take(Database::open(options.path()));
        reopen_ns = elapsed(started);
        const auto verify = Clock::now();
        verify_recovery(owner, options);
        verify_ns = elapsed(verify);
    }
    const auto wall_ns = elapsed(started);
    const auto after = take(glifistore::bench::capture_metrics());
    print_base(options, child_ns, wall_ns, checkpoint_ns);
    std::cout << ",\"child_ns\":" << child_ns << ",\"reopen_ns\":" << reopen_ns
              << ",\"verify_ns\":" << verify_ns << ",\"main_before_reopen_bytes\":" << main_before
              << ",\"wal_before_reopen_bytes\":" << wal_before
              << ",\"peak_rss_bytes\":" << after.memory.peak_bytes << ",\"process_metrics\":";
    take(glifistore::bench::write_process_metrics(std::cout, before, after, wall_ns));
    std::cout << "}\n";
}
} // namespace

int main(int argc, char** argv) try {
    const auto options = parse(argc, argv);
    require_fresh(options);
    if (options.child) {
        recovery_child(options);
    } else if (options.recovery()) {
        recovery(options, argv[0]);
    } else {
        run_clients(options);
    }
    return EXIT_SUCCESS;
} catch (const std::exception& error) {

    std::cerr << "native concurrency benchmark: " << error.what() << '\n';
    return EXIT_FAILURE;
}
