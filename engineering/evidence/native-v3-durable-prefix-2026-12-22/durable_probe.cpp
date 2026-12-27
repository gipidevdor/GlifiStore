// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "glifistore/database.hpp"
#include "reference_measurement.hpp"
#include "reference_scale_sql.hpp"
#include "storage/paged/file.hpp"
#ifdef GLIFISTORE_VFS_FAULT_TESTING
#include "vfs/fault_hook.hpp"

#include <fstream>
#endif

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace glifistore;
using glifistore::bench::Reference;
using Clock = std::chrono::steady_clock;
constexpr std::int64_t kBatch = 64;
constexpr std::string_view kSchema =
    "CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL, v1 BIGINT NOT NULL, v2 BIGINT NOT NULL)";
constexpr std::string_view kUpdate = "UPDATE sample SET v1=v1+1,v2=v2-1 WHERE id=?";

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

void require(bool condition, std::string_view diagnostic) {
    if (!condition) {
        throw std::runtime_error(std::string(diagnostic));
    }
}

std::int64_t elapsed(Clock::time_point started) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
}

std::int64_t positive(std::string_view text, std::int64_t cap) {
    std::int64_t result = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && result > 0 &&
                result <= cap,
            "invalid bounded probe coordinate");
    return result;
}

template <class Options = DatabaseOptions>
Database open_native(const std::filesystem::path& path, bool retain, bool intent = false) {
    Options options{.max_workers = 1};
    if constexpr (requires { options.retain_small_redo = true; }) {
        options.retain_small_redo = retain;
    } else {
        require(!retain, "preceding source has no retained redo profile");
    }
    if constexpr (requires { options.enable_tail_intent = true; }) {
        options.enable_tail_intent = intent;
    } else {
        require(!intent, "preceding source has no fresh-tail intent profile");
    }
    return take(Database::open(path, options));
}

template <class Owner> void native_checkpoint(Owner& owner) {
    if constexpr (requires { owner.checkpoint(); }) {
        take(owner.checkpoint());
    }
}

class Native {
  public:
    Native(const std::filesystem::path& path, bool retain, bool intent = false)
        : owner_(open_native(path, retain, intent)) {}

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

    QueryResult query(std::string_view sql) {
        return take(owner_.query(sql));
    }

    void checkpoint() {
        native_checkpoint(owner_);
    }

  private:
    Database owner_;
    std::optional<Transaction> transaction_;
    std::uint64_t changed_ = 0;
};

class External {
  public:
    External(const std::filesystem::path& path, bool, bool = false)
        : owner_(take(Reference::open(path.string(), true))) {
        require(owner_.settings().journal_mode == "wal", "reference is not in WAL mode");
    }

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

    QueryResult query(std::string_view sql) {
        return take(owner_.query(sql));
    }

    void checkpoint() {
        take(owner_.checkpoint());
    }

  private:
    Reference owner_;
};

std::string insert_sql(std::int64_t rows, std::int64_t width = 3) {
    std::string sql = "INSERT INTO sample VALUES ";
    for (std::int64_t row = 0; row < rows; ++row) {
        if (row) {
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

template <class Owner> void seed(Owner& owner, std::int64_t rows) {
    owner.begin();
    owner.execute(kSchema);
    std::vector<Value> values;
    values.reserve(static_cast<std::size_t>(kBatch * 3));
    const auto full_sql = insert_sql(kBatch);
    for (std::int64_t offset = 0; offset < rows;) {
        const auto batch = std::min(kBatch, rows - offset);
        values.clear();
        for (auto index = offset; index < offset + batch; ++index) {
            const auto key = index + 1;
            values.emplace_back(key);
            values.emplace_back(key * 2);
            values.emplace_back(-key);
        }
        const auto sql = batch == kBatch ? full_sql : insert_sql(batch);
        owner.execute(sql, values);
        require(std::cmp_equal(owner.changes(), batch), "seed cardinality differs");
        offset += batch;
    }
    owner.commit();
    owner.checkpoint();
}

void verify_result(const QueryResult& result, std::span<const std::int64_t> increments) {
    require(result.columns.size() == 3 && result.rows.size() == increments.size(),
            "durable probe result shape differs");
    for (std::size_t index = 0; index < result.rows.size(); ++index) {
        const auto key = static_cast<std::int64_t>(index) + 1;
        const std::vector<Value> expected{key, key * 2 + increments[index], -key - increments[index]};
        require(result.rows[index].values == expected, "durable probe row differs from independent oracle");
    }
}

template <class Owner> void verify(Owner& owner, std::span<const std::int64_t> increments) {
    verify_result(owner.query("SELECT id,v1,v2 FROM sample ORDER BY id"), increments);
}

void emit_samples(std::span<const std::int64_t> samples) {
    std::cout << '[';
    bool first = true;
    for (const auto sample : samples) {
        if (!first) {
            std::cout << ',';
        }
        first = false;
        std::cout << sample;
    }
    std::cout << ']';
}

template <class Owner>
void run(const std::filesystem::path& path, std::string_view mode, std::int64_t rows,
         std::int64_t operations) {
    const bool retain = mode == "retained";
    const auto wal = std::filesystem::path(path.string() + (mode == "reference" ? "-wal" : ".wal"));
    std::vector<std::int64_t> increments(static_cast<std::size_t>(rows));
    std::vector<std::int64_t> ack, prepare;
    ack.reserve(static_cast<std::size_t>(operations));
    prepare.reserve(static_cast<std::size_t>(operations));
    {
        Owner owner(path, retain);
        seed(owner, rows);
        const auto before = take(bench::capture_metrics());
        const auto all = Clock::now();
        for (std::int64_t index = 0; index < operations; ++index) {
            const auto key = (index * 7919) % rows + 1;
            const auto started = Clock::now();
            owner.begin();
            const std::array<Value, 1> parameters{key};
            owner.execute(kUpdate, parameters);
            require(std::cmp_equal(owner.changes(), 1), "update cardinality differs");
            prepare.push_back(elapsed(started));
            const auto commit_started = Clock::now();
            owner.commit();
            ack.push_back(elapsed(commit_started));
            ++increments[static_cast<std::size_t>(key - 1)];
        }
        const auto wal_before = std::filesystem::file_size(wal);
        const auto checkpoint_started = Clock::now();
        owner.checkpoint();
        const auto checkpoint_ns = elapsed(checkpoint_started);
        const auto total_ns = elapsed(all);
        const auto after = take(bench::capture_metrics());
        require(std::filesystem::file_size(wal) == 0, "explicit checkpoint left a durable prefix");
        verify(owner, increments);
        std::cout << "{\"mode\":\"" << mode << "\",\"rows\":" << rows << ",\"operations\":" << operations
                  << ",\"ack_samples_ns\":";
        emit_samples(ack);
        std::cout << ",\"prepare_samples_ns\":";
        emit_samples(prepare);
        std::cout << ",\"total_ns\":" << total_ns << ",\"checkpoint_ns\":" << checkpoint_ns
                  << ",\"wal_before_checkpoint_bytes\":" << wal_before
                  << ",\"main_bytes\":" << std::filesystem::file_size(path) << ",\"process_metrics\":";
        take(bench::write_process_metrics(std::cout, before, after, total_ns));
    }
    const auto reopened_at = Clock::now();
    Owner reopened(path, retain);
    const auto reopen_ns = elapsed(reopened_at);
    verify(reopened, increments);
    std::cout << ",\"reopen_ns\":" << reopen_ns << ",\"oracle\":\"verified\"}\n";
}

/// Prepare four distinct point edits against one root, then commit in a fixed order.
/// A coarse-conflict result is retried once against the new root so all arms emit identical rows.
void run_prepared(const std::filesystem::path& path, std::int64_t rows, std::int64_t operations) {
    constexpr std::size_t participants = 4;
    require(rows >= static_cast<std::int64_t>(participants) &&
                operations % static_cast<std::int64_t>(participants) == 0,
            "prepared workload requires complete four-writer groups");
    {
        Native initial(path, false);
        seed(initial, rows);
    }
    std::vector<std::int64_t> increments(static_cast<std::size_t>(rows));
    std::int64_t conflicts = 0;
    std::int64_t prepare_ns = 0;
    std::int64_t first_commit_ns = 0;
    std::int64_t retry_ns = 0;
    {
        auto owner = open_native(path, false);
        const auto before = take(bench::capture_metrics());
        const auto started = Clock::now();
        for (std::int64_t offset = 0; offset < operations;
             offset += static_cast<std::int64_t>(participants)) {
            std::array<std::int64_t, participants> keys{};
            std::vector<Transaction> pending;
            pending.reserve(participants);
            const auto preparation = Clock::now();
            for (std::size_t index = 0; index < participants; ++index) {
                keys[index] = ((offset + static_cast<std::int64_t>(index)) * 7919) % rows + 1;
                auto transaction = take(owner.begin_transaction());
                require(take(transaction.execute(kUpdate, keys[index])).affected_rows == 1,
                        "same-root preparation differs");
                pending.push_back(std::move(transaction));
            }
            prepare_ns += elapsed(preparation);
            for (std::size_t index = 0; index < participants; ++index) {
                const auto first = Clock::now();
                auto committed = pending[index].commit();
                first_commit_ns += elapsed(first);
                if (!committed) {
                    require(committed.error().code == ErrorCode::conflict, "unexpected same-root failure");
                    ++conflicts;
                    const auto retry = Clock::now();
                    auto replacement = take(owner.begin_transaction());
                    require(take(replacement.execute(kUpdate, keys[index])).affected_rows == 1,
                            "retry preparation differs");
                    take(replacement.commit());
                    retry_ns += elapsed(retry);
                }
                ++increments[static_cast<std::size_t>(keys[index] - 1)];
            }
        }
        native_checkpoint(owner);
        const auto total_ns = elapsed(started);
        const auto after = take(bench::capture_metrics());
        verify_result(take(owner.query("SELECT id,v1,v2 FROM sample ORDER BY id")), increments);
        require(std::filesystem::file_size(path.string() + ".wal") == 0, "prepared probe left redo");
        std::cout << "{\"mode\":\"prepared\",\"rows\":" << rows << ",\"operations\":" << operations
                  << ",\"participants\":" << participants << ",\"conflicts\":" << conflicts
                  << ",\"prepare_ns\":" << prepare_ns << ",\"first_commit_ns\":" << first_commit_ns
                  << ",\"retry_ns\":" << retry_ns << ",\"total_ns\":" << total_ns
                  << ",\"main_bytes\":" << std::filesystem::file_size(path) << ",\"process_metrics\":";
        take(bench::write_process_metrics(std::cout, before, after, total_ns));
    }
    const auto reopened_at = Clock::now();
    const auto reopened = open_native(path, false);
    const auto reopen_ns = elapsed(reopened_at);
    verify_result(take(reopened.query("SELECT id,v1,v2 FROM sample ORDER BY id")), increments);
    std::cout << ",\"reopen_ns\":" << reopen_ns << ",\"oracle\":\"verified\"}\n";
}

std::int64_t bulk_cell(std::int64_t row, std::int64_t column) {
    const auto value = row + column * 17;
    return column % 2 == 0 ? value : -value;
}

void verify_bulk_row(const Row& row, std::int64_t id, std::int64_t width) {
    require(std::cmp_equal(row.values.size(), width), "bulk row width differs");
    for (std::int64_t column = 0; column < width; ++column) {
        const auto* value = std::get_if<std::int64_t>(&row.values[static_cast<std::size_t>(column)]);
        require(value && *value == bulk_cell(id, column), "bulk row differs from all-cell oracle");
    }
}

/// Use the normal durable cursor, retaining one checked row at a time.
void verify_native_bulk(const std::filesystem::path& path, std::int64_t rows, std::int64_t width) {
    const auto file = take(storage::paged::File::open(path));
    auto epoch = take(file->pin_root_epoch());
    auto cursor = take(detail::PagedTableCursor::open(std::move(epoch), "sample", *file));
    for (std::int64_t id = 1; id <= rows; ++id) {
        auto row = take(cursor.next());
        require(row.has_value(), "bulk cursor ended early");
        verify_bulk_row(*row, id, width);
    }
    require(!take(cursor.next()), "bulk cursor exceeded admitted rows");
}

template <class Owner> void verify_public_bulk(Owner& owner, std::int64_t rows, std::int64_t width) {
    require(owner.query("SELECT COUNT(*) FROM sample").rows.at(0).values.at(0) == Value{rows},
            "bulk SQL count differs");
    for (const auto id : std::array<std::int64_t, 3>{1, rows / 2 + 1, rows}) {
        const auto result = owner.query("SELECT * FROM sample WHERE id=" + std::to_string(id));
        require(result.rows.size() == 1, "bulk SQL point differs");
        verify_bulk_row(result.rows.front(), id, width);
    }
    if constexpr (std::same_as<Owner, External>) {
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

#ifdef GLIFISTORE_VFS_FAULT_TESTING
namespace fault = glifistore::vfs::detail::testing;

/// Creation retains the descriptor opened under its exact identity-qualified staging name.
std::filesystem::path staged_main_name(const std::filesystem::path& path) {
    storage::paged::PageImage image;
    std::ifstream input(path, std::ios::binary);
    input.read(reinterpret_cast<char*>(image.data()), static_cast<std::streamsize>(image.size()));
    require(input.good(), "protocol witness cannot read its created anchor");
    const auto anchor = take(storage::paged::decode_anchor(image));
    const auto& identity = anchor.identity;
    return path.parent_path() /
           (".glifistore-paged-stage-" + std::to_string(identity.low) + "-" + std::to_string(identity.high));
}

/// Non-timed protocol witness built only against the isolated fault-enabled engine.
struct BulkProtocolWitness {
    const std::filesystem::path& main_path;
    const std::filesystem::path& wal_path;
    const std::filesystem::path& staged_path;
    std::uint64_t wal_write_bytes = 0;
    std::uint64_t main_write_bytes = 0;
    std::uint64_t private_write_bytes = 0;
    std::uint64_t wal_syncs = 0;
    std::uint64_t main_syncs = 0;
    std::uint64_t private_syncs = 0;
    std::array<char, 8> sync_order{};
    std::size_t sync_count = 0;
    bool sync_order_overflow = false;

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& self = *static_cast<BulkProtocolWitness*>(context);
        if (event.boundary != fault::Boundary::before) {
            return {};
        }
        const bool wal = event.path == self.wal_path;
        const bool main = event.path == self.main_path || event.path == self.staged_path;
        if (!wal && !main) {
            if (event.operation == fault::Operation::write) {
                self.private_write_bytes += event.requested;
            } else if (event.operation == fault::Operation::sync) {
                ++self.private_syncs;
            }
            return {};
        }
        if (event.operation == fault::Operation::write) {
            (wal ? self.wal_write_bytes : self.main_write_bytes) += event.requested;
        } else if (event.operation == fault::Operation::sync) {
            ++(wal ? self.wal_syncs : self.main_syncs);
            if (self.sync_count < self.sync_order.size()) {
                self.sync_order[self.sync_count++] = wal ? 'W' : 'M';
            } else {
                self.sync_order_overflow = true;
            }
        }
        return {};
    }

    void emit() const {
        std::cout << ",\"protocol_witness\":{\"wal_write_bytes\":" << wal_write_bytes
                  << ",\"main_write_bytes\":" << main_write_bytes
                  << ",\"private_write_bytes\":" << private_write_bytes << ",\"wal_syncs\":" << wal_syncs
                  << ",\"main_syncs\":" << main_syncs << ",\"private_syncs\":" << private_syncs
                  << ",\"sync_order\":\"" << std::string_view(sync_order.data(), sync_count)
                  << "\",\"sync_order_overflow\":" << (sync_order_overflow ? "true" : "false") << '}';
    }
};
#endif

template <class Owner>
void run_bulk(const std::filesystem::path& path, std::string_view mode, std::int64_t rows,
              std::int64_t width) {
    const auto intent = mode == "bulk-intent";
    const auto wal = std::filesystem::path(path.string() + (mode == "bulk-reference" ? "-wal" : ".wal"));
    {
        Owner owner(path, false, intent);
        std::string schema = "CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL";
        for (std::int64_t column = 1; column < width; ++column) {
            schema += ",v" + std::to_string(column) + " BIGINT NOT NULL";
        }
        schema += ')';
        owner.begin();
        owner.execute(schema);
        owner.commit();
        owner.checkpoint();
        constexpr std::int64_t batch = 32;
        const auto full_sql = insert_sql(batch, width);
        std::vector<Value> values;
        values.reserve(static_cast<std::size_t>(batch * width));
        const auto before = take(bench::capture_metrics());
        const auto all = Clock::now();
        owner.begin();
        for (std::int64_t offset = 0; offset < rows;) {
            const auto count = std::min(batch, rows - offset);
            values.clear();
            for (std::int64_t row = offset + 1; row <= offset + count; ++row) {
                for (std::int64_t column = 0; column < width; ++column) {
                    values.emplace_back(bulk_cell(row, column));
                }
            }
            const auto sql = count == batch ? full_sql : insert_sql(count, width);
            owner.execute(sql, values);
            require(std::cmp_equal(owner.changes(), count), "bulk insert cardinality differs");
            offset += count;
        }
        const auto load_ns = elapsed(all);
        const auto before_commit = take(bench::capture_metrics());
        const auto commit_at = Clock::now();
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        const auto staged_path = staged_main_name(path);
        BulkProtocolWitness witness{path, wal, staged_path};
        fault::Observer observer{&witness, BulkProtocolWitness::observe};
        {
            const fault::ObserverScope scope(observer);
            owner.commit();
        }
#else
        owner.commit();
#endif
        const auto commit_ns = elapsed(commit_at);
        const auto wal_before = std::filesystem::file_size(wal);
        const auto checkpoint_at = Clock::now();
        owner.checkpoint();
        const auto checkpoint_ns = elapsed(checkpoint_at);
        const auto durable_ns = elapsed(commit_at);
        const auto total_ns = elapsed(all);
        const auto after = take(bench::capture_metrics());
        require(std::filesystem::file_size(wal) == 0, "bulk checkpoint left WAL");
        std::cout << "{\"mode\":\"" << mode << "\",\"rows\":" << rows << ",\"columns\":" << width
                  << ",\"load_ns\":" << load_ns << ",\"commit_ns\":" << commit_ns
                  << ",\"checkpoint_ns\":" << checkpoint_ns << ",\"durable_ns\":" << durable_ns
                  << ",\"total_ns\":" << total_ns << ",\"wal_before_checkpoint_bytes\":" << wal_before
                  << ",\"main_bytes\":" << std::filesystem::file_size(path) << ",\"commit_metrics\":";
        take(bench::write_process_metrics(std::cout, before_commit, after, durable_ns));
        std::cout << ",\"process_metrics\":";
        take(bench::write_process_metrics(std::cout, before, after, total_ns));
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        witness.emit();
#endif
    }
    const auto reopened_at = Clock::now();
    {
        Owner reopened(path, false, intent);
        const auto reopen_ns = elapsed(reopened_at);
        verify_public_bulk(reopened, rows, width);
        std::cout << ",\"reopen_ns\":" << reopen_ns;
    }
    if constexpr (std::same_as<Owner, Native>) {
        verify_native_bulk(path, rows, width);
    }
    std::cout << ",\"oracle\":\"all-cells-verified\"}\n";
}

} // namespace

int main(int argc, char** argv) try {
    require(argc == 5, "usage: durable_probe mode rows operations path");
    const std::string_view mode(argv[1]);
    const auto rows = positive(argv[2], mode.starts_with("bulk-") ? 1'000'000 : 100'000);
    const auto operations = positive(argv[3], mode.starts_with("bulk-") ? 30 : 256);
    const std::filesystem::path path(argv[4]);
    require(!std::filesystem::exists(path), "probe requires an unused private database");
    if (mode == "bulk-reference") {
        run_bulk<External>(path, mode, rows, operations);
    } else if (mode == "bulk-ordinary" || mode == "bulk-intent") {
        run_bulk<Native>(path, mode, rows, operations);
    } else if (mode == "reference") {
        run<External>(path, mode, rows, operations);
    } else if (mode == "prepared") {
        run_prepared(path, rows, operations);
    } else {
        require(mode == "ordinary" || mode == "retained", "invalid probe mode");
        run<Native>(path, mode, rows, operations);
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
