// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {
using namespace glifistore;

enum class Action { commit, rollback, keep_active };

struct Workload {
    Action action;
    bool read = false;
    bool write = false;
    bool retain = false;
};

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

/// Accept the checked workload extent before allocating retained slots.
std::size_t iteration_count(std::string_view text) {
    std::size_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && value != 0 &&
                value <= 200'000,
            "invalid iteration count");
    return value;
}

Workload mode(std::string_view name) {
    if (name == "commit") {
        return {Action::commit};
    }
    if (name == "read-commit") {
        return {.action = Action::commit, .read = true};
    }
    if (name == "rollback") {
        return {Action::rollback};
    }
    if (name == "write-commit") {
        return {.action = Action::commit, .write = true};
    }
    if (name == "write-rollback") {
        return {.action = Action::rollback, .write = true};
    }
    if (name == "retain-commit") {
        return {.action = Action::commit, .retain = true};
    }
    if (name == "retain-rollback") {
        return {.action = Action::rollback, .retain = true};
    }
    if (name == "retain-write") {
        return {.action = Action::commit, .write = true, .retain = true};
    }
    require(name == "retain-active", "unknown transaction workload");
    return {.action = Action::keep_active, .retain = true};
}

/// Check the exact visible value without retaining any query output between iterations.
template <class Connection> std::int64_t read_score(Connection& connection) {
    const auto row = take(connection.query("SELECT score FROM transaction_probe WHERE id = 1"));
    require(row.rows.size() == 1 && row.rows.front().values.size() == 1, "transaction read row differs");
    return std::get<std::int64_t>(row.rows.front().values.front());
}

void sample(Workload workload, std::size_t iterations) {
    auto db = take(Database::open(":memory:", DatabaseOptions{.max_workers = 1}));
    take(db.execute("CREATE TABLE transaction_probe (id BIGINT PRIMARY KEY, score BIGINT NOT NULL)"));
    take(db.execute("INSERT INTO transaction_probe VALUES (1, 0)"));
    std::vector<Transaction> retained;
    if (workload.retain) {
        retained.reserve(iterations);
    }
    const auto before = take(platform::benchmark_resident_memory());
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
        auto transaction = take(db.begin_transaction());
        if (workload.read) {
            require(read_score(transaction) == 0, "pinned read sees an unexpected value");
        }
        if (workload.write) {
            require(take(transaction.execute("UPDATE transaction_probe SET score = score + 1 WHERE id = 1"))
                            .affected_rows == 1,
                    "private update missed its row");
        }
        if (workload.action == Action::commit) {
            const auto committed = transaction.commit();
            if (!committed) {
                throw std::runtime_error(committed.error().message);
            }
        } else if (workload.action == Action::rollback) {
            transaction.rollback();
        }
        if (workload.retain) {
            retained.push_back(std::move(transaction));
        }
    }
    const auto end = std::chrono::steady_clock::now();
    const auto after = take(platform::benchmark_resident_memory());

    const auto expected =
        workload.write && workload.action == Action::commit ? static_cast<std::int64_t>(iterations) : 0;
    require(read_score(db) == expected, "published score differs");
    require(retained.size() == (workload.retain ? iterations : 0), "retained handle count differs");
    if (!retained.empty()) {
        const std::array positions{std::size_t{0}, retained.size() / 2, retained.size() - 1};
        for (auto position : positions) {
            if (workload.action == Action::keep_active) {
                require(read_score(retained[position]) == 0, "retained active snapshot was released");
            } else {
                const auto closed = retained[position].commit();
                require(!closed && closed.error().code == ErrorCode::closed,
                        "completed context remained active");
            }
        }
    }

    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    std::cout << "{\"iterations\":" << iterations << ",\"retained\":" << retained.size()
              << ",\"score\":" << expected << ",\"elapsed_ns\":" << elapsed
              << ",\"rss_before\":" << before.current_bytes << ",\"rss_after\":" << after.current_bytes
              << ",\"peak_before\":" << before.peak_bytes << ",\"peak_after\":" << after.peak_bytes << "}\n";
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) {
        return 2;
    }
    sample(mode(argv[1]), iteration_count(argv[2]));
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
