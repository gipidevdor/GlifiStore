#include "core/state.hpp"
#include "glifistore/sql/parser.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace glifistore;
using namespace glifistore::detail;

Value key(std::size_t value, bool text) {
    if (!text) {
        return static_cast<std::int64_t>(value);
    }
    auto label = std::string(120, 'k');
    label += '\0';
    label += std::to_string(value + 100000);
    return label;
}

struct Fixture {
    CatalogState catalog;
    std::vector<std::size_t> keys;
    bool text;
    bool keyed;
};

Fixture build(std::string_view shape, std::size_t count) {
    const bool text = shape == "unordered_text" || shape == "mixed_text";
    const bool keyed = shape != "no_key";
    Fixture fixture{.catalog = {}, .keys = std::vector<std::size_t>(count), .text = text, .keyed = keyed};
    std::iota(fixture.keys.begin(), fixture.keys.end(), std::size_t{0});
    if (shape.starts_with("unordered_") || shape == "mixed_text") {
        std::mt19937 engine(726411U);
        std::ranges::shuffle(fixture.keys, engine);
    }
    if (shape == "late_bigint") {
        std::iter_swap(fixture.keys.end() - 3, fixture.keys.end() - 2);
    }
    auto& table = fixture.catalog.tables["records"];
    table.columns = {{"id", text ? SqlType::text : SqlType::bigint, keyed, false, 0},
                     {"payload", SqlType::bigint, false, false, 0}};
    table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
    const auto base_count = shape == "mixed_text" ? count * 2 / 3 : 0;
    if (base_count != 0) {
        auto base = std::make_shared<ColumnSegment>();
        base->row_count = base_count;
        base->columns.resize(table.columns.size());
        for (auto& column : base->columns) {
            column.reserve(base_count);
        }
        for (std::size_t ordinal = 0; ordinal < base_count; ++ordinal) {
            base->columns[0].push_back(key(fixture.keys[ordinal], text));
            base->columns[1].emplace_back(static_cast<std::int64_t>(ordinal));
        }
        table.base = std::move(base);
    }
    for (std::size_t ordinal = base_count; ordinal < count; ++ordinal) {
        table.delta.push_back(Row{{key(fixture.keys[ordinal], text), static_cast<std::int64_t>(ordinal)}});
    }
    return fixture;
}

void check(const Table& table, const Fixture& fixture) {
    if (table.base || table.delta.size() != fixture.keys.size()) {
        throw std::runtime_error("unexpected UPDATE row extent or shape");
    }
    Value scratch;
    for (std::size_t ordinal = 0; ordinal < fixture.keys.size(); ++ordinal) {
        const auto expected = ordinal == 0 ? std::int64_t{-1} : static_cast<std::int64_t>(ordinal);
        if (table.delta.read_cell(ordinal, 0, scratch) != key(fixture.keys[ordinal], fixture.text) ||
            table.delta.read_cell(ordinal, 1, scratch) != Value{expected}) {
            throw std::runtime_error("unexpected typed UPDATE row");
        }
    }
}

std::size_t number(std::string_view digits, std::size_t minimum, std::size_t maximum) {
    std::size_t value = 0;
    const auto end = digits.data() + digits.size();
    const auto parsed = std::from_chars(digits.data(), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end || value < minimum || value > maximum) {
        throw std::runtime_error("number outside probe admission");
    }
    return value;
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 4) {
            throw std::runtime_error("expected shape, row count and sample count");
        }
        const std::string_view shape(argv[1]);
        const auto count = number(argv[2], 3, 50000);
        const auto samples = number(argv[3], 3, 1024);
        const auto fixture = build(shape, count);
        const auto statement = sql::parse("UPDATE records SET payload = -1 WHERE payload = 0");
        if (!statement) {
            throw std::runtime_error(statement.error().message);
        }
        if (fixture.keyed) {
            auto duplicate = fixture.catalog;
            duplicate.tables.at("records").delta.push_back(
                Row{{key(fixture.keys[0], fixture.text), static_cast<std::int64_t>(count)}});
            auto rejected = run_statement(duplicate, *statement, {});
            if (rejected || rejected.error().code != ErrorCode::constraint ||
                rejected.error().message != "duplicate PRIMARY KEY") {
                throw std::runtime_error("unexpected duplicate diagnostic");
            }
        }
        for (std::size_t repeat = 0; repeat <= samples; ++repeat) {
            auto candidate = fixture.catalog;
            const auto start = std::chrono::steady_clock::now();
            const auto result = run_statement(candidate, *statement, {});
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - start);
            if (!result || result->affected_rows != 1) {
                throw std::runtime_error("unexpected UPDATE outcome or affected-row count");
            }
            check(candidate.tables.at("records"), fixture);
            if (repeat != 0) {
                std::cout << elapsed.count() << '\n';
            }
        }
        std::cout << "verified " << (samples + 1) * count << " typed rows\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
