// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/paged_catalog_reader.hpp"
#include "glifistore/database.hpp"
#include "platform/benchmark_child_process.hpp"
#include "reference_measurement.hpp"
#include "reference_scale_sql.hpp"
#include "storage/paged/file.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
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
constexpr auto kPointSchema =
    "CREATE TABLE sample (id INTEGER PRIMARY KEY NOT NULL, v1 BIGINT NOT NULL, v2 BIGINT NOT NULL)";
constexpr auto kUpdate = "UPDATE sample SET v1=v1+1,v2=v2-1 WHERE id=?";
constexpr std::int64_t kMaxOperations = 48;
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
    bool external = false;
};

[[nodiscard]] Mode mode_at(std::string_view name) {
    require(name == "default" || name == "immediate" || name == "explicit" || name == "reference",
            "unknown small-checkpoint profile");
    return {name, name == "reference"};
}

/// The exact earlier source uses its original ordinary default for the default arm.
template <class Options = DatabaseOptions>
[[nodiscard]] Database open_native(const std::filesystem::path& path, Mode mode = {"immediate"}) {
    Options options{.max_workers = 1};
    options.enable_deferred_checkpoint = mode.name == "explicit";
    options.retain_small_redo = mode.name == "retained";
    if constexpr (requires { options.enable_small_deferred_commit = true; }) {
        options.enable_small_deferred_commit = mode.name == "default";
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

    [[nodiscard]] QueryResult query(std::string_view sql, std::span<const Value> parameters = {}) {
        return take(owner_.query(sql, parameters));
    }

    void checkpoint() {
        take(owner_.checkpoint());
    }

    void consolidate() {
        take(owner_.consolidate());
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

    [[nodiscard]] QueryResult query(std::string_view sql, std::span<const Value> parameters = {}) {
        return take(owner_.query(sql, parameters));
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

[[nodiscard]] std::filesystem::path wal_name(const std::filesystem::path& path, Mode mode) {
    return path.string() + (mode.external ? "-wal" : ".wal");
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
        Owner seed(path, {"immediate"});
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
        std::cout << "{\"workload\":\"bulk\",\"mode\":\"" << mode.name << "\",\"rows\":" << rows
                  << ",\"columns\":" << width << ",\"load_ns\":" << load_ns << ",\"commit_ns\":" << commit_ns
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

/// Prepare identical rows outside the measured interval and qualify actual placement.
template <class Owner>
void seed_mixed(const std::filesystem::path& path, std::int64_t rows, bool consolidated) {
    {
        Owner owner(path, {"immediate"});
        owner.begin();
        owner.execute(kPointSchema);
        insert_rows(owner, rows, 3, 64, point_cell);
        owner.commit();
        if constexpr (std::same_as<Owner, NativeSession>) {
            if (consolidated) {
                owner.consolidate();
            }
        }
        owner.checkpoint();
    }
    if constexpr (std::same_as<Owner, NativeSession>) {
        const auto file = take(storage::paged::File::open(path));
        const auto metadata = take(detail::read_paged_catalog_metadata(*file));
        require(metadata.tables.size() == 1 &&
                    metadata.tables.front().table.segment_manifest.is_null() != consolidated,
                "mixed fixture did not establish the requested physical placement");
    }
}

[[nodiscard]] std::int64_t operation_key(std::int64_t rows, std::int64_t operation) noexcept {
    return operation % 3 == 2 ? rows + operation + 1 : operation + 1;
}

void verify_mixed_row(const Row& row, std::int64_t key, bool updated) {
    const auto step = static_cast<std::int64_t>(updated);
    const std::array<Value, 3> wanted{key, point_cell(key, 1) + step, point_cell(key, 2) - step};
    require(std::ranges::equal(row.values, wanted), "mixed row oracle differs");
}

template <class Owner> void mutate(Owner& owner, std::int64_t rows, std::int64_t operation) {
    const auto key = operation_key(rows, operation);
    const std::array<Value, 3> values{key, point_cell(key, 1), point_cell(key, 2)};
    switch (operation % 3) {
    case 0:
        owner.execute(kUpdate, std::span{values}.first(1));
        break;
    case 1:
        owner.execute("DELETE FROM sample WHERE id=?", std::span{values}.first(1));
        break;
    default:
        owner.execute("INSERT INTO sample VALUES (?,?,?)", values);
        break;
    }
    require(owner.changes() == 1, "mixed mutation affected count differs");
}

template <class Owner> void verify_mixed_point(Owner& owner, std::int64_t rows, std::int64_t operation) {
    const auto key = operation_key(rows, operation);
    const std::array<Value, 1> parameters{key};
    const auto result = owner.query("SELECT id,v1,v2 FROM sample WHERE id=?", parameters);
    require(result.rows.size() == static_cast<std::size_t>(operation % 3 != 1),
            "committed point visibility differs");
    if (!result.rows.empty()) {
        verify_mixed_row(result.rows.front(), key, operation % 3 == 0);
    }
}

template <class Owner> void verify_mixed(Owner& owner, std::int64_t rows, std::int64_t operations) {
    const auto result = owner.query("SELECT id,v1,v2 FROM sample ORDER BY id");
    require(result.columns == std::vector<std::string>{"id", "v1", "v2"}, "mixed labels differ");
    std::size_t ordinal = 0;
    for (std::int64_t key = 1; key <= rows; ++key) {
        if (key <= operations && (key - 1) % 3 == 1) {
            continue;
        }
        verify_mixed_row(result.rows.at(ordinal++), key, key <= operations && (key - 1) % 3 == 0);
    }
    for (std::int64_t operation = 2; operation < operations; operation += 3) {
        verify_mixed_row(result.rows.at(ordinal++), operation_key(rows, operation), false);
    }
    require(result.rows.size() == ordinal, "mixed result contains extra rows");
}

void emit_samples(std::span<const std::int64_t> samples) {
    std::cout << '[';
    for (std::size_t index = 0; index < samples.size(); ++index) {
        if (index != 0) {
            std::cout << ',';
        }
        std::cout << samples[index];
    }
    std::cout << ']';
}

template <class Owner>
void run_mixed(const std::filesystem::path& path, Mode mode, std::string_view placement, std::int64_t rows,
               std::int64_t operations) {
    require(rows >= operations, "mixed fixtures require disjoint row identities");
    seed_mixed<Owner>(path, rows, placement == "consolidated");
    const auto wal = wal_name(path, mode);
    std::vector<std::int64_t> prepare_samples(static_cast<std::size_t>(operations));
    std::vector<std::int64_t> commit_samples(static_cast<std::size_t>(operations));
    std::vector<std::int64_t> read_samples(static_cast<std::size_t>(operations));
    {
        Owner owner(path, mode);
        const auto before = take(bench::capture_metrics());
        const auto started = Clock::now();
        for (std::int64_t operation = 0; operation < operations; ++operation) {
            const auto index = static_cast<std::size_t>(operation);
            const auto prepare_at = Clock::now();
            owner.begin();
            mutate(owner, rows, operation);
            prepare_samples[index] = elapsed(prepare_at);
            const auto commit_at = Clock::now();
            owner.commit();
            commit_samples[index] = elapsed(commit_at);
            const auto read_at = Clock::now();
            verify_mixed_point(owner, rows, operation);
            read_samples[index] = elapsed(read_at);
        }
        const auto wal_before = std::filesystem::file_size(wal);
        const auto checkpoint_at = Clock::now();
        owner.checkpoint();
        const auto checkpoint_ns = elapsed(checkpoint_at);
        const auto total_ns = elapsed(started);
        const auto after = take(bench::capture_metrics());
        require(std::filesystem::file_size(wal) == 0, "mixed checkpoint left WAL bytes");
        std::cout << "{\"workload\":\"mixed\",\"mode\":\"" << mode.name << "\",\"placement\":\"" << placement
                  << "\",\"rows\":" << rows << ",\"operations\":" << operations << ",\"prepare_samples_ns\":";
        emit_samples(prepare_samples);
        std::cout << ",\"commit_samples_ns\":";
        emit_samples(commit_samples);
        std::cout << ",\"read_samples_ns\":";
        emit_samples(read_samples);
        std::cout << ",\"checkpoint_ns\":" << checkpoint_ns << ",\"total_ns\":" << total_ns
                  << ",\"wal_before_checkpoint_bytes\":" << wal_before
                  << ",\"main_bytes\":" << std::filesystem::file_size(path) << ",\"process_metrics\":";
        take(bench::write_process_metrics(std::cout, before, after, total_ns));
        verify_mixed(owner, rows, operations);
    }
    const auto reopen_at = Clock::now();
    Owner reopened(path, mode);
    const auto reopen_ns = elapsed(reopen_at);
    verify_mixed(reopened, rows, operations);
    std::cout << ",\"reopen_ns\":" << reopen_ns << ",\"oracle\":\"all-cells-verified\"}\n";
}

/// The stopped child retains a synchronized nonempty prefix without closing its database.
void loss_child(const std::filesystem::path& path, bool fresh, bool retained_mode) {
    NativeSession owner(path, {retained_mode ? "retained" : "default"});
    if (fresh) {
        constexpr std::int64_t rows = 1000;
        owner.begin();
        insert_rows(owner, rows, 3, 64, point_cell);
        owner.commit();
        verify_mixed(owner, rows, 0);
    } else {
        constexpr std::int64_t rows = 100;
        constexpr std::int64_t operations = 3;
        for (std::int64_t operation = 0; operation < operations; ++operation) {
            owner.begin();
            mutate(owner, rows, operation);
            owner.commit();
            verify_mixed_point(owner, rows, operation);
        }
    }
    require(std::filesystem::file_size(wal_name(path, {"default"})) > 0,
            "automatic loss fixture did not retain a prefix");
    take(platform::benchmark_process_loss_stop());
}

void process_loss(const std::filesystem::path& executable, const std::filesystem::path& path, bool fresh,
                  bool retained_mode) {
    const std::int64_t rows = fresh ? 1000 : 100;
    const std::int64_t operations = fresh ? 0 : 3;
    seed_mixed<NativeSession>(path, fresh ? 0 : rows, false);
    std::array arguments{std::filesystem::absolute(executable).string(),
                         std::string{fresh           ? "loss-fresh-child"
                                     : retained_mode ? "loss-retained-child"
                                                     : "loss-child"},
                         path.string()};
    take(platform::benchmark_interrupt_child_process(arguments));
    const auto wal = wal_name(path, {"default"});
    const auto retained = std::filesystem::file_size(wal);
    require(retained > 0 && retained <= storage::paged::kRetainedWalBytes,
            "stopped and killed child has no bounded retained authority");
    const auto publication = retained_mode ? 1U : 4U;
    std::size_t records = 0;
    {
        namespace paged = storage::paged;
        std::ifstream input(wal, std::ios::binary);
        std::optional<paged::Anchor> previous;
        for (std::uint64_t offset = 0; offset < retained;) {
            require(retained - offset >= paged::kWalHeaderBytes, "process-loss prefix has a short header");
            std::array<char, paged::kWalHeaderBytes> header_bytes;
            input.seekg(static_cast<std::streamoff>(offset));
            input.read(header_bytes.data(), static_cast<std::streamsize>(header_bytes.size()));
            require(input.good(), "cannot read stopped-child header");
            const auto bytes = std::as_bytes(std::span{header_bytes});
            require(std::to_integer<unsigned int>(bytes[111]) == publication,
                    "process-loss retention mode differs");
            const auto header = take(paged::decode_wal_header(bytes));
            require(!previous || header.base == *previous, "process-loss prefix is not consecutive");
            if (!retained_mode) {
                require(header.deferred_home() &&
                            header.target.high_water - header.base.high_water == header.frame_count &&
                            header.target.root.id == header.target.high_water,
                        "automatic mixed prefix is not an entirely fresh ordered tail");
            }
            const auto stored = take(paged::wal_stored_extent(header));
            require(stored <= retained - offset, "process-loss record exceeds its admitted extent");
            const auto aligned = paged::retained_wal_extent(stored);
            require(aligned <= retained - offset, "process-loss record alignment exceeds extent");
            offset += aligned;
            previous = header.target;
            ++records;
        }
        require(records == (fresh ? 1U : 3U), "process-loss sibling records drained before the stop");
    }
    {
        NativeSession reopened(path, {"immediate"});
        verify_mixed(reopened, rows, operations);
        require(std::filesystem::file_size(wal) == 0,
                "ordinary reopen did not recover and retire process-loss prefix");
    }
    std::cout << "{\"oracle\":\"process-loss-all-cells-verified\",\"rows\":" << rows
              << ",\"operations\":" << (fresh ? 1 : operations) << ",\"retained_bytes\":" << retained
              << ",\"publication\":" << publication << ",\"records\":" << records << "}\n";
}
} // namespace

int main(int argc, char** argv) try {
    require(argc >= 2, "usage: small-checkpoint-probe mixed MODE LAYOUT ROWS OPERATIONS FILE; bulk MODE ROWS "
                       "COLUMNS FILE; loss FILE");
    const std::string_view workload(argv[1]);
    if (workload == "loss" || workload == "loss-child" || workload == "loss-fresh" ||
        workload == "loss-fresh-child" || workload == "loss-retained" || workload == "loss-retained-child") {
        require(argc == 3, "process-loss witness requires one private fixture");
        const std::filesystem::path path(argv[2]);
        const bool fresh = workload == "loss-fresh" || workload == "loss-fresh-child";
        const bool retained_mode = workload == "loss-retained" || workload == "loss-retained-child";
        if (workload == "loss-child" || workload == "loss-fresh-child" || workload == "loss-retained-child") {
            loss_child(path, fresh, retained_mode);
        } else {
            require_fresh(path);
            process_loss(argv[0], path, fresh, retained_mode);
        }
    } else if (workload == "bulk") {
        require(argc == 6, "bulk fixture needs mode, rows, columns and fresh file path");
        const auto mode = mode_at(argv[2]);
        const auto rows = positive(argv[3], 10'000);
        const auto columns = positive(argv[4], 30);
        const std::filesystem::path path(argv[5]);
        require_fresh(path);
        if (mode.external) {
            run_bulk<ExternalSession>(path, mode, rows, columns);
        } else {
            run_bulk<NativeSession>(path, mode, rows, columns);
        }
    } else {
        require(workload == "mixed" && argc == 7,
                "mixed fixture needs mode, placement, rows, operations and fresh file path");
        const auto mode = mode_at(argv[2]);
        const std::string_view placement(argv[3]);
        require(placement == "delta" || placement == "consolidated", "unknown mixed layout");
        const auto rows = positive(argv[4], kMaxPointRows);
        const auto operations = positive(argv[5], kMaxOperations);
        const std::filesystem::path path(argv[6]);
        require_fresh(path);
        if (mode.external) {
            run_mixed<ExternalSession>(path, mode, placement, rows, operations);
        } else {
            run_mixed<NativeSession>(path, mode, placement, rows, operations);
        }
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
