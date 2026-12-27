// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "glifistore/database.hpp"
#include "reference_measurement.hpp"
#include "reference_scale_sql.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <barrier>
#include <charconv>
#include <chrono>
#include <concepts>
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
#include <variant>
#include <vector>

namespace {
using namespace glifistore;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;
constexpr auto kPointSchema =
    "CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL, v1 BIGINT NOT NULL, v2 BIGINT NOT NULL)";
constexpr auto kUpdate = "UPDATE sample SET v1=v1+1,v2=v2-1 WHERE id=?";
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
    bool intent = false;
    bool external = false;
    bool deferred = false;
};

[[nodiscard]] Mode mode_at(std::string_view name) {
    if (name == "ordinary" || name == "bulk-ordinary" || name == "bulk-default") {
        return {name};
    }
    if (name == "cow" || name == "bulk-cow") {
        return {.name = name, .cow = true};
    }
    if (name == "bulk-deferred") {
        return {.name = name, .deferred = true};
    }
    if (name == "bulk-cow-deferred") {
        return {.name = name, .cow = true, .deferred = true};
    }
    if (name == "group") {
        return {.name = name, .group = true};
    }
    if (name == "group-cow") {
        return {.name = name, .group = true, .cow = true};
    }
    if (name == "bulk-intent") {
        return {.name = name, .intent = true};
    }
    require(name == "reference" || name == "bulk-reference", "unknown measured profile");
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
    if constexpr (requires { options.enable_tail_intent = true; }) {
        options.enable_tail_intent = mode.intent;
    } else {
        require(!mode.intent, "preceding source has no tail-intent mode");
    }
    if constexpr (requires { options.enable_deferred_checkpoint = true; }) {
        options.enable_deferred_checkpoint = mode.deferred;
    } else {
        require(!mode.deferred, "preceding source has no deferred checkpoint mode");
    }
    if constexpr (requires { options.enable_large_cow_commit = false; }) {
        options.enable_large_cow_commit = mode.name == "bulk-default";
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

    [[nodiscard]] QueryResult query(std::string_view sql) {
        return take(owner_.query(sql));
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

    [[nodiscard]] QueryResult query(std::string_view sql) {
        return take(owner_.query(sql));
    }

    void checkpoint() {
        take(owner_.checkpoint());
    }

  private:
    Reference owner_;
};

[[nodiscard]] std::string insert_sql(std::int64_t rows, std::int64_t width) {
    std::string sql = "INSERT INTO sample VALUES ";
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

/// Reuse one bound INSERT shape across the exact prior bulk and point datasets.
template <class Owner, class Cell>
void insert_rows(Owner& owner, std::int64_t rows, std::int64_t width, std::int64_t batch, const Cell& cell) {
    const auto full_sql = insert_sql(batch, width);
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
        const auto sql = count == batch ? full_sql : insert_sql(count, width);
        owner.execute(sql, values);
        require(std::cmp_equal(owner.changes(), count), "fixture insert cardinality differs");
        offset += count;
    }
}

[[nodiscard]] std::int64_t point_cell(std::int64_t row, std::int64_t column) noexcept {
    return column == 0 ? row : column == 1 ? row * 2 : -row;
}

[[nodiscard]] std::int64_t bulk_cell(std::int64_t row, std::int64_t column) noexcept {
    const auto value = row + column * 17;
    return column % 2 == 0 ? value : -value;
}

template <class Session> void seed_point(const std::filesystem::path& path, std::int64_t rows) {
    Session owner(path, {"ordinary"});
    owner.begin();
    owner.execute(kPointSchema);
    insert_rows(owner, rows, 3, 64, point_cell);
    owner.commit();
    owner.checkpoint();
}

[[nodiscard]] std::int64_t edit_key(std::size_t operation, std::int64_t rows) noexcept {
    return (static_cast<std::int64_t>(operation) * 7919) % rows + 1;
}

[[nodiscard]] std::vector<bool> expected_edits(std::int64_t rows, std::size_t operations) {
    std::vector<bool> edited(static_cast<std::size_t>(rows));
    for (std::size_t index = 0; index < operations; ++index) {
        const auto key = static_cast<std::size_t>(edit_key(index, rows) - 1);
        require(!edited[key], "fixture's writer identities must be disjoint");
        edited[key] = true;
    }
    return edited;
}

void verify_point(const QueryResult& result, const std::vector<bool>& edited) {
    require(result.columns == std::vector<std::string>{"id", "v1", "v2"} &&
                result.rows.size() == edited.size(),
            "point workload result extent differs");
    for (std::size_t row = 0; row < edited.size(); ++row) {
        const auto key = static_cast<std::int64_t>(row + 1);
        const auto step = static_cast<std::int64_t>(edited[row]);
        const std::array<Value, 3> wanted{key, point_cell(key, 1) + step, point_cell(key, 2) - step};
        require(std::ranges::equal(result.rows[row].values, wanted),
                "point workload all-cell oracle differs");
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

/// A native client has one private staged writer and joins a simultaneous commit wave.
class NativeClient {
  public:
    explicit NativeClient(const Database& owner) noexcept : owner_(owner) {}

    void prepare(std::int64_t key, Sample& sample) {
        const auto started = Clock::now();
        stage(key);
        sample.prepare_ns = elapsed(started);
    }

    void submit(std::int64_t key, Sample& sample) {
        const auto started = Clock::now();
        for (std::size_t attempt = 0; attempt < 2; ++attempt) {
            auto outcome = pending_->commit();
            pending_.reset();
            if (outcome) {
                sample.commit_ns = elapsed(started);
                return;
            }
            require(outcome.error().code == ErrorCode::conflict && attempt == 0,
                    "unrecoverable native prepared-writer outcome");
            ++sample.conflicts;
            stage(key);
        }
        throw std::runtime_error("unexpected bounded retry exhaustion");
    }

  private:
    void stage(std::int64_t key) {
        pending_.emplace(take(owner_.begin_transaction()));
        const std::array<Value, 1> parameters{key};
        require(take(pending_->execute(kUpdate, parameters)).affected_rows == 1,
                "native writer affected count differs");
    }

    const Database& owner_;
    std::optional<Transaction> pending_;
};

/// A reference client submits under its own durable connection. The reference permits one
/// writer at a time, so a client-side writer gate avoids retries while another staged writer
/// holds that authority. Its wait is measured inside prepare and submission latency.
class ExternalClient {
  public:
    ExternalClient(const std::filesystem::path& path, std::mutex& writer)
        : owner_(open_locked(path, writer)), writer_(writer) {}

    void prepare(std::int64_t, Sample&) const noexcept {}

    void submit(std::int64_t key, Sample& sample) {
        const auto started = Clock::now();
        std::scoped_lock lock(writer_);
        take(owner_->execute("BEGIN"));
        try {
            const std::array<Value, 1> parameters{key};
            take(owner_->execute(kUpdate, parameters));
            require(owner_->changes() == 1, "reference writer affected count differs");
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
    std::uintmax_t wal_before = 0;
};

/// All started clients reach the same three round barriers even after an unexpected failure.
/// The separate release latch admits the complete cohort before the measured interval starts.
template <class MakeClient, class Checkpoint>
[[nodiscard]] TimedWork measure_writers(const MakeClient& make_client, const Checkpoint& checkpoint,
                                        const std::filesystem::path& wal, std::int64_t rows,
                                        std::size_t operations, std::size_t participants) {
    using Client = std::invoke_result_t<const MakeClient&>;
    std::vector<Sample> samples(operations);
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
                    const auto key = edit_key(operation, rows);
                    round.arrive_and_wait();
                    const auto started = Clock::now();
                    if (!errors[index]) {
                        try {
                            client->prepare(key, sample);
                        } catch (...) {
                            errors[index] = std::current_exception();
                        }
                    }
                    round.arrive_and_wait();
                    const auto submitted = Clock::now();
                    if (!errors[index]) {
                        try {
                            client->submit(key, sample);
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
    const auto wal_before = std::filesystem::file_size(wal);
    const auto checkpoint_at = Clock::now();
    checkpoint();
    const auto checkpoint_ns = elapsed(checkpoint_at);
    const auto total = elapsed(started);
    const auto after = take(bench::capture_metrics());
    require(std::filesystem::file_size(wal) == 0, "point checkpoint left retained bytes");
    return {std::move(samples), before, after, total, checkpoint_ns, wal_before};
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
                const TimedWork& timed, std::int64_t reopen_ns,
                std::optional<std::uint64_t> before_generation, std::optional<std::uint64_t> after_generation,
                std::uintmax_t main_bytes) {
    std::size_t conflicts = 0;
    for (const auto& sample : timed.samples) {
        conflicts += sample.conflicts;
    }
    std::cout << "{\"mode\":\"" << mode.name << "\",\"rows\":" << rows << ",\"operations\":" << operations
              << ",\"participants\":" << participants << ",\"conflicts\":" << conflicts
              << ",\"prepare_samples_ns\":";
    emit_samples(timed.samples, &Sample::prepare_ns);
    std::cout << ",\"commit_samples_ns\":";
    emit_samples(timed.samples, &Sample::commit_ns);
    std::cout << ",\"submission_samples_ns\":";
    emit_samples(timed.samples, &Sample::submission_ns);
    std::cout << ",\"operation_samples_ns\":";
    emit_samples(timed.samples, &Sample::operation_ns);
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
               std::size_t participants) {
    require(rows >= static_cast<std::int64_t>(operations) && operations % participants == 0,
            "point workload needs unique identities and complete rounds");
    const auto edited = expected_edits(rows, operations);
    constexpr auto verification = "SELECT id,v1,v2 FROM sample ORDER BY id";
    const auto wal = wal_name(path, mode);
    if (mode.external) {
        seed_point<ExternalSession>(path, rows);
        const auto timed = [&] {
            auto control = open_reference(path);
            std::mutex writer;
            auto result =
                measure_writers([&] { return ExternalClient(path, writer); },
                                [&] { take(control.checkpoint()); }, wal, rows, operations, participants);
            verify_point(take(control.query(verification)), edited);
            return result;
        }();
        const auto reopened_at = Clock::now();
        const auto reopened = open_reference(path);
        const auto reopen_ns = elapsed(reopened_at);
        verify_point(take(reopened.query(verification)), edited);
        emit_point(mode, rows, operations, participants, timed, reopen_ns, {}, {},
                   std::filesystem::file_size(path));
        return;
    }
    seed_point<NativeSession>(path, rows);
    const auto before_generation = generation(path);
    const auto timed = [&] {
        const auto owner = open_native(path, mode);
        auto result = measure_writers([&] { return NativeClient(owner); }, [&] { take(owner.checkpoint()); },
                                      wal, rows, operations, participants);
        verify_point(take(owner.query(verification)), edited);
        return result;
    }();
    const auto reopened_at = Clock::now();
    std::int64_t reopen_ns = 0;
    {
        const auto reopened = open_native(path, mode);
        reopen_ns = elapsed(reopened_at);
        verify_point(take(reopened.query(verification)), edited);
    }
    const auto after_generation = generation(path);
    require(after_generation > before_generation && after_generation - before_generation <= operations &&
                after_generation - before_generation >= operations / participants,
            "actual committed generation count differs from the admitted commit cohort");
    if (!mode.group || participants == 1) {
        require(after_generation - before_generation == operations,
                "ordinary or singleton commits must each publish one generation");
    }
    emit_point(mode, rows, operations, participants, timed, reopen_ns, before_generation, after_generation,
               std::filesystem::file_size(path));
}

void verify_bulk_row(const Row& row, std::int64_t id, std::int64_t width) {
    require(std::cmp_equal(row.values.size(), width), "bulk row width differs");
    for (std::int64_t column = 0; column < width; ++column) {
        const auto* value = std::get_if<std::int64_t>(&row.values[static_cast<std::size_t>(column)]);
        require(value && *value == bulk_cell(id, column), "bulk all-cell oracle differs");
    }
}

void verify_native_bulk(const std::filesystem::path& path, std::int64_t rows, std::int64_t width) {
    const auto file = take(storage::paged::File::open(path));
    auto epoch = take(file->pin_root_epoch());
    auto cursor = take(detail::PagedTableCursor::open(std::move(epoch), "sample", *file));
    for (std::int64_t row = 1; row <= rows; ++row) {
        const auto reached = take(cursor.next());
        require(reached.has_value(), "bulk cursor ended early");
        verify_bulk_row(*reached, row, width);
    }
    require(!take(cursor.next()), "bulk cursor exceeded admitted rows");
}

template <class Owner> void verify_bulk(Owner& owner, std::int64_t rows, std::int64_t width) {
    require(owner.query("SELECT COUNT(*) FROM sample").rows.at(0).values.at(0) == Value{rows},
            "bulk SQL count differs");
    for (const auto id : std::array<std::int64_t, 3>{1, rows / 2 + 1, rows}) {
        const auto result = owner.query("SELECT * FROM sample WHERE id=" + std::to_string(id));
        require(result.rows.size() == 1, "bulk SQL point differs");
        verify_bulk_row(result.rows.front(), id, width);
    }
    if constexpr (std::same_as<Owner, ExternalSession>) {
        for (std::int64_t low = 1; low <= rows;) {
            constexpr std::int64_t batch = 10'000;
            const auto count = std::min(batch, rows - low + 1);
            const auto result = owner.query("SELECT * FROM sample WHERE id >= " + std::to_string(low) +
                                            " AND id < " + std::to_string(low + count) + " ORDER BY id");
            require(std::cmp_equal(result.rows.size(), count), "bulk reference window differs");
            for (std::int64_t index = 0; index < count; ++index) {
                verify_bulk_row(result.rows[static_cast<std::size_t>(index)], low + index, width);
            }
            low += count;
        }
    }
}

template <class Owner>
void run_bulk(const std::filesystem::path& path, Mode mode, std::int64_t rows, std::int64_t width) {
    const auto wal = wal_name(path, mode);
    {
        Owner seed(path, {"ordinary"});
        std::string schema = "CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL";
        for (std::int64_t column = 1; column < width; ++column) {
            schema += ",v" + std::to_string(column) + " BIGINT NOT NULL";
        }
        schema += ')';
        seed.begin();
        seed.execute(schema);
        seed.commit();
        seed.checkpoint();
    }
    {
        Owner owner(path, mode);
        const auto before = take(bench::capture_metrics());
        const auto all = Clock::now();
        owner.begin();
        insert_rows(owner, rows, width, 32, bulk_cell);
        const auto load_ns = elapsed(all);
        const auto before_commit = take(bench::capture_metrics());
        const auto commit_at = Clock::now();
        owner.commit();
        const auto commit_ns = elapsed(commit_at);
        const auto wal_before = std::filesystem::file_size(wal);
        const auto checkpoint_at = Clock::now();
        owner.checkpoint();
        const auto checkpoint_ns = elapsed(checkpoint_at);
        const auto durable_ns = elapsed(commit_at);
        const auto total_ns = elapsed(all);
        const auto after = take(bench::capture_metrics());
        require(std::filesystem::file_size(wal) == 0, "bulk checkpoint left WAL");
        std::cout << "{\"mode\":\"" << mode.name << "\",\"rows\":" << rows << ",\"columns\":" << width
                  << ",\"load_ns\":" << load_ns << ",\"commit_ns\":" << commit_ns
                  << ",\"checkpoint_ns\":" << checkpoint_ns << ",\"durable_ns\":" << durable_ns
                  << ",\"total_ns\":" << total_ns << ",\"wal_before_checkpoint_bytes\":" << wal_before
                  << ",\"main_bytes\":" << std::filesystem::file_size(path) << ",\"commit_metrics\":";
        take(bench::write_process_metrics(std::cout, before_commit, after, durable_ns));
        std::cout << ",\"process_metrics\":";
        take(bench::write_process_metrics(std::cout, before, after, total_ns));
    }
    const auto reopened_at = Clock::now();
    {
        Owner reopened(path, mode);
        const auto reopen_ns = elapsed(reopened_at);
        verify_bulk(reopened, rows, width);
        std::cout << ",\"reopen_ns\":" << reopen_ns;
    }
    if constexpr (std::same_as<Owner, NativeSession>) {
        verify_native_bulk(path, rows, width);
    }
    std::cout << ",\"oracle\":\"all-cells-verified\"}\n";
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
    require(argc >= 2,
            "usage: group_cow_probe MODE ROWS OPERATIONS PARTICIPANTS FILE; bulk MODE ROWS COLUMNS FILE");
    const auto mode = mode_at(argv[1]);
    if (mode.name.starts_with("bulk-")) {
        require(argc == 5, "bulk fixture needs mode, rows, columns and fresh file path");
        const auto rows = positive(argv[2], 1'000'000);
        const auto columns = positive(argv[3], 30);
        const std::filesystem::path path(argv[4]);
        require_fresh(path);
        if (mode.external) {
            run_bulk<ExternalSession>(path, mode, rows, columns);
        } else {
            run_bulk<NativeSession>(path, mode, rows, columns);
        }
    } else {
        require(argc == 6, "point fixture needs mode, rows, operations, participants and fresh file path");
        const auto rows = positive(argv[2], kMaxPointRows);
        const auto operations = static_cast<std::size_t>(positive(argv[3], kMaxOperations));
        const auto participants = static_cast<std::size_t>(positive(argv[4], 8));
        require(participants == 1 || participants == 2 || participants == 4 || participants == 8,
                "point fixture requires 1, 2, 4 or 8 clients");
        const std::filesystem::path path(argv[5]);
        require_fresh(path);
        run_point(path, mode, rows, operations, participants);
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
