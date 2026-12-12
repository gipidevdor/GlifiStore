// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the stock comparison's owners, connection settings and checked
// checkpoint.
#define main glifistore_stock_comparison_main
#include "sqlite_comparison.cpp"
#undef main

#include "../common/text_keys.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <stdexcept>
#include <type_traits>

namespace {

namespace keys = glifistore::bench::text_keys;

constexpr std::int64_t kUpdatedPayload = -2'024'001;
constexpr std::size_t kSingleWidth = 2;
constexpr std::size_t kCompositeWidth = 3;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct WriteFixture {
    std::size_t rows;
    bool composite;

    [[nodiscard]] std::size_t update_row() const noexcept {
        return rows / 2;
    }

    [[nodiscard]] std::size_t delete_row() const noexcept {
        return rows / 3;
    }

    [[nodiscard]] std::size_t width() const noexcept {
        return composite ? kCompositeWidth : kSingleWidth;
    }

    [[nodiscard]] std::string_view update_sql() const noexcept {
        return composite ? "UPDATE entries SET payload = ? WHERE (tenant, code) = (?, ?)"
                         : "UPDATE entries SET payload = ? WHERE code = ?";
    }

    [[nodiscard]] std::string_view delete_sql() const noexcept {
        return composite ? "DELETE FROM entries WHERE (tenant, code) = (?, ?)"
                         : "DELETE FROM entries WHERE code = ?";
    }

    [[nodiscard]] std::string_view select_sql() const noexcept {
        return composite ? "SELECT tenant, code, payload FROM entries" : "SELECT code, payload FROM entries";
    }

    /// Append the equality parameters in declared primary-key order.
    void append_key(std::vector<Value>& values, std::size_t row) const {
        if (composite) {
            values.emplace_back(keys::tenant(row));
        }
        values.emplace_back(keys::code(row, composite));
    }
};

/// Create matching bound SQL batches with fixture construction outside the
/// measurement.
std::vector<Batch> make_write_batches(const WriteFixture& fixture) {
    std::vector<Batch> result;
    result.reserve((fixture.rows + kBatchRows - 1) / kBatchRows);
    for (std::size_t first = 0; first < fixture.rows; first += kBatchRows) {
        const auto count = std::min(kBatchRows, fixture.rows - first);
        Batch batch{"INSERT INTO entries VALUES ", {}, count};
        batch.parameters.reserve(fixture.width() * count);
        for (std::size_t index = 0; index < count; ++index) {
            if (index != 0) {
                batch.sql += ',';
            }
            batch.sql += fixture.composite ? "(?,?,?)" : "(?,?)";
            const auto row = first + index;
            fixture.append_key(batch.parameters, row);
            batch.parameters.emplace_back(keys::payload(row));
        }
        result.push_back(std::move(batch));
    }
    return result;
}

/// Check every key and value without depending on an unordered scan's row
/// order.
class FinalOracle {
  public:
    explicit FinalOracle(WriteFixture fixture) : fixture_(fixture), seen_(fixture.rows) {}

    void record(std::string_view tenant, std::string_view code, std::int64_t value) {
        require(code.size() == 12 && code.starts_with("key-"), "invalid result key bytes");
        auto row = take(number(code.substr(4)));
        if (fixture_.composite) {
            require(tenant.size() == 13 && tenant.starts_with("tenant-"), "invalid tenant key bytes");
            const auto group = take(number(tenant.substr(7)));
            require(group <= fixture_.rows / keys::kCodesPerTenant && row < keys::kCodesPerTenant,
                    "composite key outside the fixture");
            row += group * keys::kCodesPerTenant;
        }
        require(row < fixture_.rows && row != fixture_.delete_row() && seen_[row] == 0,
                "unexpected or repeated final key");
        const auto expected = row == fixture_.update_row() ? kUpdatedPayload : keys::payload(row);
        require(value == expected, "incorrect final payload");
        seen_[row] = 1;
        ++count_;
    }

    void finish() const {
        require(count_ == fixture_.rows - 1, "final state has missing rows");
    }

  private:
    WriteFixture fixture_;
    std::vector<unsigned char> seen_;
    std::size_t count_ = 0;
};

void check_final(const Database& database, const WriteFixture& fixture) {
    const auto result = take(database.query(fixture.select_sql()));
    const auto expected_names = fixture.composite ? std::vector<std::string>{"tenant", "code", "payload"}
                                                  : std::vector<std::string>{"code", "payload"};
    require(result.columns == expected_names, "GlifiStore column names differ");
    FinalOracle oracle(fixture);
    for (const auto& row : result.rows) {
        require(row.values.size() == fixture.width(), "GlifiStore row width differs");
        const auto tenant = fixture.composite ? std::string_view(std::get<std::string>(row.values.front()))
                                              : std::string_view{};
        oracle.record(tenant, std::get<std::string>(row.values[fixture.width() - 2]),
                      std::get<std::int64_t>(row.values.back()));
    }
    oracle.finish();
}

std::string_view checked_reference_text(sqlite3_stmt* statement, int column) {
    require(sqlite3_column_type(statement, column) == SQLITE_TEXT, "reference key type differs");
    const auto* bytes = sqlite3_column_text(statement, column);
    const auto size = sqlite3_column_bytes(statement, column);
    require(bytes && size >= 0, "missing reference TEXT result");
    return {reinterpret_cast<const char*>(bytes), static_cast<std::size_t>(size)};
}

void check_final(sqlite3* database, const WriteFixture& fixture) {
    auto statement = take(prepare(database, fixture.select_sql()));
    auto* handle = statement.get();
    const auto width = static_cast<int>(fixture.width());
    require(sqlite3_column_count(handle) == width, "reference row width differs");
    const auto* code_name = sqlite3_column_name(handle, width - 2);
    const auto* payload_name = sqlite3_column_name(handle, width - 1);
    require(code_name && payload_name && std::string_view(code_name) == "code" &&
                std::string_view(payload_name) == "payload",
            "reference column names differ");
    if (fixture.composite) {
        const auto* tenant_name = sqlite3_column_name(handle, 0);
        require(tenant_name && std::string_view(tenant_name) == "tenant", "reference tenant column differs");
    }
    FinalOracle oracle(fixture);
    int status;
    while ((status = sqlite3_step(handle)) == SQLITE_ROW) {
        require(sqlite3_column_type(handle, width - 1) == SQLITE_INTEGER, "reference payload type differs");
        oracle.record(fixture.composite ? checked_reference_text(handle, 0) : std::string_view{},
                      checked_reference_text(handle, width - 2), sqlite3_column_int64(handle, width - 1));
    }
    require(status == SQLITE_DONE, "reference final state scan rejected");
    oracle.finish();
    take(finish(database, statement));
}

struct WriteObservation {
    PointTimings insert;
    PointTimings update;
    PointTimings remove;
    std::optional<Settings> reference_settings;
    std::uintmax_t main_bytes = 0;
    std::uintmax_t wal_bytes = 0;
    std::uint64_t peak_before_oracle = 0;
};

/// Bind the exact batch and check its affected row count. The caller retains
/// every borrowed value.
void execute_reference_batch(sqlite3* database, sqlite3_stmt* statement, std::span<const Value> args,
                             std::size_t count) {
    require(std::cmp_equal(sqlite3_bind_parameter_count(statement), args.size()) &&
                args.size() <= kCompositeWidth * kBatchRows && count <= kBatchRows,
            "reference mutation dimensions differ");
    for (std::size_t index = 0; index < args.size(); ++index) {
        const auto position = static_cast<int>(index + 1);
        const auto& value = args[index];
        const auto* string = std::get_if<std::string>(&value);
        const auto status = string ? sqlite3_bind_text64(statement, position, string->data(), string->size(),
                                                         SQLITE_STATIC, SQLITE_UTF8)
                                   : sqlite3_bind_int64(statement, position, std::get<std::int64_t>(value));
        if (status != SQLITE_OK) {
            throw std::runtime_error(sqlite_error(database, "reference TEXT-key bind").message);
        }
    }
    if (sqlite3_step(statement) != SQLITE_DONE) {
        throw std::runtime_error(sqlite_error(database, "reference TEXT-key write").message);
    }
    require(sqlite3_changes(database) == static_cast<int>(count), "reference affected row count differs");
    require(sqlite3_reset(statement) == SQLITE_OK && sqlite3_clear_bindings(statement) == SQLITE_OK,
            "reference statement reuse failed");
}

/// Measure one transaction, including prepare and execution in the first
/// interval.
template <typename Mutate>
PointTimings observe_native_write(const Database& database, const std::filesystem::path& path, Mode mode,
                                  Mutate mutate) {
    PointTimings result;
    const auto started = Clock::now();
    auto transaction = take(database.begin_transaction());
    mutate(transaction);
    result.prepare_ns = elapsed(started);
    const auto commit_started = Clock::now();
    take(transaction.commit());
    result.commit_ns = elapsed(commit_started);
    result.commit_and_checkpoint_ns = result.commit_ns;
    if (mode == Mode::file) {
        result.wal_bytes_after_commit = take(wal_size(path, false));
        require(*result.wal_bytes_after_commit == 0, "GlifiStore commit did not retire the WAL");
    }
    return result;
}

/// Retire the reference WAL explicitly to reach the same accounted file
/// boundary.
template <typename Mutate>
PointTimings observe_reference_write(sqlite3* database, const std::filesystem::path& path, Mode mode,
                                     Mutate mutate) {
    PointTimings result;
    const auto started = Clock::now();
    take(execute(database, "BEGIN"));
    mutate(database);
    result.prepare_ns = elapsed(started);
    const auto commit_started = Clock::now();
    take(execute(database, "COMMIT"));
    result.commit_ns = elapsed(commit_started);
    result.commit_and_checkpoint_ns = result.commit_ns;
    if (mode == Mode::file) {
        result.wal_bytes_after_commit = take(wal_size(path, true));
        require(*result.wal_bytes_after_commit > 0, "reference commit produced no WAL frames");
        const auto checkpoint_started = Clock::now();
        take(checkpoint(database));
        result.checkpoint_ns = elapsed(checkpoint_started);
        result.commit_and_checkpoint_ns += *result.checkpoint_ns;
        require(take(wal_size(path, true)) == 0, "reference checkpoint did not retire the WAL");
    }
    return result;
}

void native_write(glifistore::Transaction& transaction, std::string_view sql, std::span<const Value> args,
                  std::size_t count) {
    const auto changed = take(transaction.execute(sql, args));
    require(changed.affected_rows == count, "GlifiStore affected row count differs");
}

void reference_write(sqlite3* database, std::string_view sql, std::span<const Value> args,
                     std::size_t count) {
    auto statement = take(prepare(database, sql));
    execute_reference_batch(database, statement.get(), args, count);
    take(finish(database, statement));
}

WriteObservation native_writes(const std::filesystem::path& path, Mode mode, const WriteFixture& fixture,
                               std::span<const Batch> batches, std::span<const Value> update,
                               std::span<const Value> remove) {
    WriteObservation result;
    {
        auto database = take(Database::open(path, glifistore::DatabaseOptions{.max_workers = 1}));
        take(database.execute(keys::create(fixture.composite, false)));
        result.insert = observe_native_write(database, path, mode, [&](auto& transaction) {
            for (const auto& batch : batches) {
                native_write(transaction, batch.sql, batch.parameters, batch.rows);
            }
        });
        result.update = observe_native_write(database, path, mode, [&](auto& transaction) {
            native_write(transaction, fixture.update_sql(), update, 1);
        });
        result.remove = observe_native_write(database, path, mode, [&](auto& transaction) {
            native_write(transaction, fixture.delete_sql(), remove, 1);
        });
        result.peak_before_oracle = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
        check_final(database, fixture);
    }
    if (mode == Mode::file) {
        const auto reopened = take(Database::open(path, glifistore::DatabaseOptions{.max_workers = 1}));
        check_final(reopened, fixture);
    }
    return result;
}

WriteObservation reference_writes(const std::filesystem::path& path, Mode mode, const WriteFixture& fixture,
                                  std::span<const Batch> batches, std::span<const Value> update,
                                  std::span<const Value> remove) {
    auto owner = take(open_sqlite(path));
    auto* database = owner.get();
    take(execute(database, "PRAGMA page_size=16384"));
    take(execute(database, "PRAGMA cache_size=-2000"));
    WriteObservation result;
    result.reference_settings = take(configure_sqlite(database, mode));
    require(take(pragma(database, "PRAGMA page_size")) == Value{std::int64_t{16384}} &&
                take(pragma(database, "PRAGMA cache_size")) == Value{std::int64_t{-2000}},
            "reference page and cache settings differ");
    take(execute(database, keys::create(fixture.composite, true)));
    if (mode == Mode::file) {
        take(checkpoint(database));
    }

    result.insert = observe_reference_write(database, path, mode, [&](auto* handle) {
        // A full and a final short statement are the only SQL shapes in this
        // fixture.
        StatementOwner full;
        StatementOwner tail;
        for (const auto& batch : batches) {
            auto& current = batch.rows == kBatchRows ? full : tail;
            if (!current) {
                current = take(prepare(handle, batch.sql));
            }
            execute_reference_batch(handle, current.get(), batch.parameters, batch.rows);
        }
        if (full) {
            take(finish(handle, full));
        }
        if (tail) {
            take(finish(handle, tail));
        }
    });
    result.update = observe_reference_write(database, path, mode, [&](auto* handle) {
        reference_write(handle, fixture.update_sql(), update, 1);
    });
    result.remove = observe_reference_write(database, path, mode, [&](auto* handle) {
        reference_write(handle, fixture.delete_sql(), remove, 1);
    });
    result.peak_before_oracle = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
    check_final(database, fixture);
    take(close_sqlite(owner));
    if (mode == Mode::file) {
        auto reopened = take(open_sqlite(path));
        check_final(reopened.get(), fixture);
        take(close_sqlite(reopened));
    }
    return result;
}

void emit_operation(std::string_view name, const PointTimings& timing) {
    std::cout << ',' << json_string(name) << ":{\"prepare_ns\":" << timing.prepare_ns
              << ",\"commit_ns\":" << timing.commit_ns << ",\"checkpoint_ns\":";
    if (timing.checkpoint_ns) {
        std::cout << *timing.checkpoint_ns;
    } else {
        std::cout << "null";
    }
    std::cout << ",\"commit_and_checkpoint_ns\":" << timing.commit_and_checkpoint_ns
              << ",\"total_ns\":" << timing.prepare_ns + timing.commit_and_checkpoint_ns
              << ",\"wal_bytes_after_commit\":";
    if (timing.wal_bytes_after_commit) {
        std::cout << *timing.wal_bytes_after_commit;
    } else {
        std::cout << "null";
    }
    std::cout << '}';
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 6, "usage: text-key-writes BACKEND MODE KEY_COLUMNS ROWS SCRATCH");
    const std::string_view backend = argv[1];
    const std::string_view mode_name = argv[2];
    const auto key_columns = take(number(argv[3]));
    const auto rows = take(number(argv[4]));
    require(backend == "glifistore" || backend == "reference", "unknown backend");
    require(mode_name == "memory" || mode_name == "file", "unknown mode");
    require((key_columns == 1 || key_columns == 2) && rows >= 6 && rows <= kMaximumRows, "fixture bounds");
    const auto mode = mode_name == "file" ? Mode::file : Mode::memory;
    const bool reference = backend == "reference";
    const WriteFixture fixture{rows, key_columns == 2};
    const auto batches = make_write_batches(fixture);
    std::vector<Value> update{kUpdatedPayload};
    std::vector<Value> remove;
    fixture.append_key(update, fixture.update_row());
    fixture.append_key(remove, fixture.delete_row());
    const auto scratch = take(Scratch::create(argv[5]));
    const auto path =
        mode == Mode::file ? scratch->directory() / (reference ? "reference.db" : "native.gsdb") : ":memory:";
    auto observation = reference ? reference_writes(path, mode, fixture, batches, update, remove)
                                 : native_writes(path, mode, fixture, batches, update, remove);
    if (mode == Mode::file) {
        Sample extents;
        take(inspect_and_remove(path, reference, extents));
        observation.main_bytes = extents.main_bytes;
        observation.wal_bytes = extents.wal_bytes;
        require(observation.main_bytes > 0 && observation.wal_bytes == 0, "incorrect final file extents");
    }
    take(scratch->cleanup());
    std::cout << "{\"record\":\"sample\",\"backend\":" << json_string(backend)
              << ",\"mode\":" << json_string(mode_name) << ",\"key_columns\":" << key_columns
              << ",\"rows\":" << rows << ",\"batch_rows\":" << kBatchRows << ",\"survivors\":" << rows - 1
              << ",\"validated_live\":true,\"validated_reopen\":" << std::boolalpha << (mode == Mode::file)
              << ",\"peak_before_oracle_bytes\":" << observation.peak_before_oracle
              << ",\"main_bytes\":" << observation.main_bytes << ",\"wal_bytes\":" << observation.wal_bytes;
    if (observation.reference_settings) {
        std::cout << ",\"reference_version\":" << json_string(sqlite3_libversion())
                  << ",\"reference_source_id\":" << json_string(sqlite3_sourceid())
                  << ",\"settings\":{\"journal_mode\":"
                  << json_string(observation.reference_settings->journal_mode);
        for (const auto& [name, value] : observation.reference_settings->pragmas) {
            std::cout << ',' << json_string(name) << ':' << value;
        }
        std::cout << '}';
    }
    emit_operation("insert", observation.insert);
    emit_operation("update", observation.update);
    emit_operation("delete", observation.remove);
    std::cout << "}\n";
    std::cout.flush();
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
