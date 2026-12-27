#include "core/state.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/database.hpp"
#include "glifistore/storage/snapshot_file.hpp"
#include "vfs/fault_hook.hpp"
#include "vfs/native_file.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;
using Clock = std::chrono::steady_clock;
using storage::Snapshot;
using storage::SnapshotFile;
namespace fault = glifistore::vfs::detail::testing;
namespace fs = std::filesystem;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

std::int64_t elapsed(Clock::time_point first, Clock::time_point last) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(last - first).count();
}

struct Sample {
    std::int64_t disabled_ns = 0;
    std::int64_t enabled_ns = 0;
};

Sample paired(std::size_t iteration, const auto& measure) {
    const bool enabled_first = iteration % 2 != 0;
    Sample result;
    for (const bool enabled : {enabled_first, !enabled_first}) {
        (enabled ? result.enabled_ns : result.disabled_ns) = measure(enabled);
    }
    return result;
}

void report(std::string_view phase, std::size_t rows, std::size_t bytes, std::size_t workers,
            std::size_t pair, Sample sample, std::uint64_t oracle) {
    if (pair != 0 || phase.ends_with("-first")) {
        std::cout << phase << ',' << rows << ',' << bytes << ',' << workers << ',' << pair << ','
                  << (pair % 2 ? "enabled" : "disabled") << ',' << sample.disabled_ns << ','
                  << sample.enabled_ns << ',' << oracle << '\n';
        std::cout.flush();
    }
}

Value value_at(std::size_t index, bool text = false) {
    if (index % 13 == 0) {
        return std::monostate{};
    }
    if (text) {
        return std::string(192, static_cast<char>('a' + index % 26));
    }
    return static_cast<std::int64_t>((index * 17 + 19) % 1009);
}

DatabaseOptions control(std::size_t workers) {
    DatabaseOptions options;
    options.max_workers = workers;
    options.enable_parallel_queries = false;
    options.enable_catalog_wide_consolidation = false;
    options.enable_parallel_select_scans = false;
    options.enable_parallel_consolidation_ranges = false;
    options.enable_parallel_snapshot_pages = false;
    options.enable_parallel_snapshot_checksum = false;
    options.enable_parallel_wal_frames = false;
    return options;
}

void insert(Transaction& tx, std::size_t first, std::size_t count, bool text = false) {
    constexpr std::size_t batch_limit = 512;
    for (std::size_t index = 0; index < count;) {
        const auto batch = std::min(batch_limit, count - index);
        std::string sql = "INSERT INTO readings VALUES (?)";
        std::vector<Value> values;
        values.reserve(batch);
        for (std::size_t row = 0; row < batch; ++row) {
            if (row != 0) {
                sql += ", (?)";
            }
            values.push_back(value_at(first + index + row, text));
        }
        require(take(tx.execute(sql, std::span<const Value>(values))).affected_rows == batch,
                "insert count differs");
        index += batch;
    }
}

Database prepare_database(DatabaseOptions options, std::size_t rows, bool text = false,
                          bool consolidate = true) {
    auto database = take(Database::open(":memory:", options));
    auto tx = take(database.begin_transaction());
    take(tx.execute(text ? "CREATE TABLE readings (n TEXT) STORAGE HYBRID"
                         : "CREATE TABLE readings (n BIGINT) STORAGE HYBRID"));
    insert(tx, 0, rows, text);
    success(tx.commit());
    if (consolidate) {
        success(database.consolidate());
    }
    return database;
}

void count_probe(std::size_t workers, std::size_t pairs) {
    for (const auto rows : {8191U, 8192U, 32768U, 65536U, 99968U}) {
        auto options = control(workers);
        auto disabled = prepare_database(options, rows);
        options.enable_parallel_select_scans = true;
        auto enabled = prepare_database(options, rows);
        for (const bool filtered : {true, false}) {
            std::int64_t expected = 0;
            for (std::size_t row = 0; row < rows; ++row) {
                const auto value = value_at(row);
                const auto* integer = std::get_if<std::int64_t>(&value);
                expected += integer && (!filtered || *integer >= 500);
            }
            const std::string_view query =
                filtered ? "SELECT COUNT(*) FROM readings WHERE n >= 500" : "SELECT COUNT(n) FROM readings";
            const auto measure = [&](bool parallel, std::size_t repetitions) {
                auto& database = parallel ? enabled : disabled;
                const auto start = Clock::now();
                for (std::size_t rep = 0; rep < repetitions; ++rep) {
                    const auto actual = take(database.query(query));
                    require(actual.rows.size() == 1 && actual.rows.front().values.size() == 1 &&
                                actual.rows.front().values.front() == Value{expected},
                            "count differs from integer oracle");
                }
                return elapsed(start, Clock::now()) / static_cast<std::int64_t>(repetitions);
            };
            if (filtered) {
                report("count-filter-first", rows, 0, workers, 0,
                       paired(0, [&](bool on) { return measure(on, 1); }),
                       static_cast<std::uint64_t>(expected));
            }
            for (std::size_t pair = 0; pair <= pairs; ++pair) {
                report(filtered ? "count-filter" : "count-column", rows, 0, workers, pair,
                       paired(pair, [&](bool on) { return measure(on, 128); }),
                       static_cast<std::uint64_t>(expected));
            }
        }
    }
}

Value output_value(std::size_t row) {
    if (row % 17 == 0) {
        return std::monostate{};
    }
    return row % 223 == 1 ? std::int64_t{10000} : static_cast<std::int64_t>(row % 97);
}

Database prepare_outputs(DatabaseOptions options, std::size_t rows) {
    auto db = take(Database::open(":memory:", options));
    auto tx = take(db.begin_transaction());
    take(tx.execute("CREATE TABLE output_rows (id BIGINT, n BIGINT, bucket BIGINT) STORAGE HYBRID"));
    constexpr std::size_t batch_limit = 512;
    for (std::size_t first = 0; first < rows;) {
        const auto batch = std::min(batch_limit, rows - first);
        std::string statement = "INSERT INTO output_rows VALUES ";
        std::vector<Value> values;
        values.reserve(batch * 2);
        for (auto index = first; index < first + batch; ++index) {
            if (index != first) {
                statement += ',';
            }
            statement += "(?, ?, 0)";
            values.emplace_back(static_cast<std::int64_t>(index));
            values.push_back(output_value(index));
        }
        require(take(tx.execute(statement, std::span<const Value>(values))).affected_rows == batch,
                "projection fixture insert count differs");
        first += batch;
    }
    success(tx.commit());
    success(db.consolidate());
    return db;
}

void output_probe(std::size_t workers, std::size_t pairs) {
    const auto plan = [](std::string_view phase, std::string_view sql, std::size_t repeats) {
        return std::tuple{phase, sql, repeats};
    };
    for (const auto rows : {16384U, 32768U, 65536U, 99968U}) {
        auto options = control(workers);
        auto disabled = prepare_outputs(options, rows);
        options.enable_parallel_select_scans = true;
        auto enabled = prepare_outputs(options, rows);
        const auto non_null = static_cast<std::int64_t>(rows - (rows + 16) / 17);
        std::vector<std::int64_t> selected;
        for (std::size_t index = 0; index < rows; ++index) {
            if (output_value(index) == Value{std::int64_t{10000}}) {
                selected.push_back(static_cast<std::int64_t>(index));
            }
        }
        for (const auto& [phase, sql, repeats] :
             {plan("fixed-projection", "SELECT id, n, bucket FROM output_rows", 3),
              plan("bigint-mask", "SELECT id FROM output_rows WHERE n >= 10000", 64),
              plan("group-count", "SELECT COUNT(n), COUNT(*) FROM output_rows GROUP BY bucket", 6)}) {
            const auto verify = [&](const QueryResult& result) {
                if (phase == "group-count") {
                    require(result.rows.size() == 1 &&
                                result.rows.front().values ==
                                    std::vector<Value>{non_null, static_cast<std::int64_t>(rows)},
                            "group count differs from the exact integer oracle");
                } else if (phase == "bigint-mask") {
                    require(result.rows.size() == selected.size(), "mask result size differs");
                    for (std::size_t index = 0; index < selected.size(); ++index) {
                        require(result.rows[index].values == std::vector<Value>{selected[index]},
                                "mask result ordinal differs");
                    }
                } else {
                    require(result.rows.size() == rows &&
                                result.columns == std::vector<std::string>{"id", "n", "bucket"},
                            "projection result shape differs");
                    for (std::size_t index = 0; index < rows; ++index) {
                        const auto& cells = result.rows[index].values;
                        require(cells.size() == 3 && cells[0] == Value{static_cast<std::int64_t>(index)} &&
                                    cells[1] == output_value(index) && cells[2] == Value{std::int64_t{0}},
                                "projected value or ordinal differs");
                    }
                }
            };
            const auto measure = [&](bool on, std::size_t repetitions) {
                std::int64_t elapsed_ns = 0;
                for (std::size_t index = 0; index < repetitions; ++index) {
                    const auto start = Clock::now();
                    const auto result = take((on ? enabled : disabled).query(sql));
                    elapsed_ns += elapsed(start, Clock::now());
                    verify(result);
                }
                return elapsed_ns / static_cast<std::int64_t>(repetitions);
            };
            const auto oracle = phase == "group-count"   ? static_cast<std::uint64_t>(non_null)
                                : phase == "bigint-mask" ? selected.size()
                                                         : rows;
            report(std::string(phase) + "-first", rows, 0, workers, 0,
                   paired(0, [&](bool on) { return measure(on, 1); }), oracle);
            for (std::size_t pair = 1; pair <= pairs; ++pair) {
                report(phase, rows, 0, workers, pair,
                       paired(pair, [&](bool on) { return measure(on, repeats); }), oracle);
            }
        }
    }
}

void verify_rows(const Database& database, std::size_t rows, bool text) {
    const auto selected = take(database.query("SELECT n FROM readings"));
    require(selected.rows.size() == rows && selected.columns == std::vector<std::string>{"n"},
            "consolidated shape differs");
    for (std::size_t row = 0; row < rows; ++row) {
        const auto& cells = selected.rows[row].values;
        require(cells.size() == 1 && cells.front() == value_at(row, text), "consolidated cell differs");
    }
}

void consolidation_probe(std::size_t workers, std::size_t pairs) {
    for (const bool text : {false, true}) {
        for (const auto base_rows : {511U, 8191U, 32768U, 99967U}) {
            auto options = control(workers);
            auto disabled = prepare_database(options, base_rows, text, false);
            options.enable_parallel_consolidation_ranges = true;
            auto enabled = prepare_database(options, base_rows, text, false);
            const std::string phase = text ? "consolidate-text" : "consolidate-bigint";
            const auto measure = [&](bool parallel) {
                const auto start = Clock::now();
                const auto result = (parallel ? enabled : disabled).consolidate();
                const auto end = Clock::now();
                success(std::move(result));
                return elapsed(start, end);
            };
            const auto verify = [&](std::size_t rows) {
                verify_rows(disabled, rows, text);
                verify_rows(enabled, rows, text);
            };
            const auto initial = paired(0, measure);
            verify(base_rows);
            report(phase + "-first", base_rows, 0, workers, 0, initial, base_rows);
            for (std::size_t pair = 0; pair <= pairs; ++pair) {
                for (auto* database : {&disabled, &enabled}) {
                    auto tx = take(database->begin_transaction());
                    insert(tx, base_rows + pair, 1, text);
                    success(tx.commit());
                }
                const auto sample = paired(pair, measure);
                const auto rows = base_rows + pair + 1;
                verify(rows);
                report(phase, rows, 0, workers, pair, sample, rows);
            }
        }
    }
}

struct CommitClock {
    Clock::time_point first_wal_effect{};
    Clock::time_point header_written{};
    Clock::time_point before_footer{};

    static fault::Decision observe(void* context, const fault::Event& event) noexcept {
        auto& self = *static_cast<CommitClock*>(context);
        if (self.first_wal_effect == Clock::time_point{} && event.operation == fault::Operation::resize &&
            event.boundary == fault::Boundary::before && event.path.native().ends_with(".wal")) {
            self.first_wal_effect = Clock::now();
        } else if (event.operation == fault::Operation::write && event.path.native().ends_with(".wal")) {
            if (event.offset == 0 && event.requested == 128 && event.boundary == fault::Boundary::after) {
                self.header_written = Clock::now();
            }
            if (event.offset != 0 && event.requested == 32 && event.boundary == fault::Boundary::before) {
                self.before_footer = Clock::now();
            }
        }
        return {};
    }
};

struct RunDirectory {
    fs::path path;

    explicit RunDirectory(const fs::path& root)
        : path(root / ("run-" + std::to_string(Clock::now().time_since_epoch().count()))) {
        require(fs::create_directory(path), "create owned probe child scratch directory");
    }

    ~RunDirectory() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

void snapshot_probe(const fs::path& root, std::size_t workers, std::size_t pairs) {
    constexpr std::size_t mib = 1024 * 1024;
    for (const auto bytes : {4 * mib + 17, 16 * mib + 17, 48 * mib + 17}) {
        for (const std::string_view phase : {"checksum-pre-wal", "pages-pre-wal", "combined-pre-wal"}) {
            const RunDirectory directory(root);
            const auto disabled_path = directory.path / "disabled.gsdb";
            const auto enabled_path = directory.path / "enabled.gsdb";
            std::vector<std::byte> content(bytes);
            for (std::size_t index = 0; index < bytes; ++index) {
                content[index] = static_cast<std::byte>((index * 17 + index / 256 + 73) % 251);
            }
            {
                auto seed = take(SnapshotFile::open(disabled_path));
                success(seed->commit(content, 1));
            }
            require(fs::copy_file(disabled_path, enabled_path), "clone matched snapshot bytes");
            detail::DatabaseState disabled;
            disabled.file = take(SnapshotFile::open(disabled_path));
            disabled.max_workers = workers;
            detail::DatabaseState enabled;
            enabled.file = take(SnapshotFile::open(enabled_path));
            enabled.max_workers = workers;
            enabled.enable_parallel_snapshot_checksum = phase != "pages-pre-wal";
            enabled.enable_parallel_snapshot_pages = phase != "checksum-pre-wal";
            for (std::size_t pair = 0; pair <= pairs; ++pair) {
                content[8] ^= std::byte{1};
                const auto sample = paired(pair, [&](bool parallel) {
                    auto& database = parallel ? enabled : disabled;
                    Snapshot next{pair + 2, content};
                    CommitClock clock;
                    fault::Observer observer{&clock, CommitClock::observe};
                    const std::lock_guard lock(database.commit_mutex);
                    const fault::ObserverScope scope(observer);
                    const auto start = Clock::now();
                    success(database.commit_snapshot(std::move(next)));
                    require(clock.first_wal_effect != Clock::time_point{}, "missing first WAL resize");
                    return elapsed(start, clock.first_wal_effect);
                });
                const auto expected = glifistore::core::crc32c(content);
                for (auto* database : {&disabled, &enabled}) {
                    const auto snapshot = take(database->file->read());
                    require(snapshot.generation == pair + 2 && snapshot.payload == content,
                            "committed snapshot differs from oracle");
                }
                std::array<std::byte, storage::kSnapshotPageBytes> roots{};
                for (const auto& file_path : {disabled_path, enabled_path}) {
                    glifistore::vfs::detail::NativeFile file;
                    require(take(file.open_existing(file_path)), "open committed root bytes");
                    for (const auto offset : {std::uint64_t{0}, std::uint64_t{storage::kSnapshotPageBytes}}) {
                        success(file.read(offset, roots));
                        require(take(glifistore::core::read_le<std::uint32_t>(roots, 40)) == expected,
                                "persisted CRC differs from the independent portable checksum");
                    }
                }
                report(pair == 0 ? std::string(phase) + "-first" : std::string(phase), 0, bytes, workers,
                       pair, sample, expected);
            }
            require(enabled.executor != nullptr && disabled.executor == nullptr,
                    "snapshot modes differ from the expected admission");
        }
    }
}

void wal_frame_probe(const fs::path& root, std::size_t workers, std::size_t pairs) {
    constexpr std::size_t page_bytes = storage::kSnapshotPageBytes;
    for (const auto frames : {128U, 256U, 1024U, 2048U}) {
        const RunDirectory directory(root);
        const auto disabled_path = directory.path / "frames-disabled.gsdb";
        const auto enabled_path = directory.path / "frames-enabled.gsdb";
        std::vector<std::byte> content(frames * page_bytes - 17, std::byte{0x52});
        auto seed = take(SnapshotFile::open(disabled_path));
        success(seed->commit(content, 1));
        seed.reset();
        require(fs::copy_file(disabled_path, enabled_path), "clone matched dense snapshot");
        detail::DatabaseState disabled;
        detail::DatabaseState enabled;
        disabled.file = take(SnapshotFile::open(disabled_path));
        enabled.file = take(SnapshotFile::open(enabled_path));
        disabled.max_workers = enabled.max_workers = workers;
        enabled.enable_parallel_wal_frames = true;
        for (std::size_t pair = 0; pair <= pairs; ++pair) {
            for (std::size_t offset = 0; offset < content.size(); offset += page_bytes) {
                content[offset] ^= std::byte{1};
            }
            Sample through_footer;
            const auto frame_loop = paired(pair, [&](bool on) {
                auto& database = on ? enabled : disabled;
                Snapshot next{pair + 2, content};
                CommitClock clock;
                fault::Observer observer{&clock, CommitClock::observe};
                const std::lock_guard lock(database.commit_mutex);
                const fault::ObserverScope scope(observer);
                const auto start = Clock::now();
                success(database.commit_snapshot(std::move(next)));
                require(clock.header_written != Clock::time_point{} &&
                            clock.before_footer > clock.header_written,
                        "missing ordered WAL header and footer events");
                (on ? through_footer.enabled_ns : through_footer.disabled_ns) =
                    elapsed(start, clock.before_footer);
                const auto actual = take(database.file->read());
                require(actual.generation == pair + 2 && actual.payload == content,
                        "dense commit payload or generation differs");
                return elapsed(clock.header_written, clock.before_footer);
            });
            const auto expected = glifistore::core::crc32c(content);
            for (const auto& path : {disabled_path, enabled_path}) {
                glifistore::vfs::detail::NativeFile file;
                require(take(file.open_existing(path)), "open committed dense snapshot root");
                std::array<std::byte, page_bytes> bytes;
                for (const auto offset : {std::uint64_t{0}, std::uint64_t{page_bytes}}) {
                    success(file.read(offset, bytes));
                    require(take(glifistore::core::read_le<std::uint32_t>(bytes, 40)) == expected,
                            "dense commit differs from portable CRC32C");
                }
            }
            report(pair == 0 ? "wal-frame-loop-first" : "wal-frame-loop", 0, content.size(), workers, pair,
                   frame_loop, expected);
            report(pair == 0 ? "wal-through-footer-first" : "wal-through-footer", 0, content.size(), workers,
                   pair, through_footer, expected);
        }
        const auto minimum = std::max(std::size_t{8}, enabled.parallel_thresholds.snapshot_wal_min_frames);
        require(disabled.executor == nullptr && (enabled.executor != nullptr) == (frames >= minimum),
                "dense frame count does not match pool admission");
    }
}

std::size_t number(std::string_view text, std::size_t low, std::size_t high) {
    std::size_t value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    require(result.ec == std::errc{} && result.ptr == text.data() + text.size() && value >= low &&
                value <= high,
            "numeric probe argument is out of range");
    return value;
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 5, "usage: probe SCRATCH WORKERS PAIRS all|query|storage");
    const std::filesystem::path scratch(argv[1]);
    require(std::filesystem::is_directory(scratch), "scratch argument must select an existing directory");
    const auto workers = number(argv[2], 2, 16);
    const auto pairs = number(argv[3], 1, 16);
    const std::string_view mode(argv[4]);
    require(mode == "all" || mode == "query" || mode == "storage", "unknown probe mode");
    std::cout << "phase,rows,bytes,workers,pair,first,disabled_ns,enabled_ns,oracle\n";
    if (mode == "all" || mode == "query") {
        count_probe(workers, pairs);
        consolidation_probe(workers, pairs);
        output_probe(workers, pairs);
    }
    if (mode == "all" || mode == "storage") {
        snapshot_probe(scratch, workers, pairs);
        wal_frame_probe(scratch, workers, pairs);
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
