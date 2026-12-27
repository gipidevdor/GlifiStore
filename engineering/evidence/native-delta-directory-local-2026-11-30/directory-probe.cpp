#include "core/delta_rows.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

struct Allocations {
    std::size_t calls = 0;
    std::size_t bytes = 0;
};

thread_local Allocations* measured_allocations = nullptr;

void* allocate(std::size_t size) {
    if (void* bytes = std::malloc(size == 0 ? 1 : size)) {
        if (measured_allocations) {
            ++measured_allocations->calls;
            measured_allocations->bytes += size;
        }
        return bytes;
    }
    throw std::bad_alloc();
}

class CountAllocations {
  public:
    explicit CountAllocations(Allocations& counts) noexcept : old_(measured_allocations) {
        measured_allocations = &counts;
    }

    CountAllocations(const CountAllocations&) = delete;
    CountAllocations& operator=(const CountAllocations&) = delete;

    ~CountAllocations() {
        measured_allocations = old_;
    }

  private:
    Allocations* old_;
};

} // namespace

void* operator new(std::size_t size) {
    return allocate(size);
}

void* operator new[](std::size_t size) {
    return allocate(size);
}

void operator delete(void* bytes) noexcept {
    std::free(bytes);
}

void operator delete[](void* bytes) noexcept {
    std::free(bytes);
}

void operator delete(void* bytes, std::size_t) noexcept {
    std::free(bytes);
}

void operator delete[](void* bytes, std::size_t) noexcept {
    std::free(bytes);
}

namespace {

using glifistore::Row;
using glifistore::Value;
using glifistore::detail::DeltaRows;
using Clock = std::chrono::steady_clock;

struct Geometry {
    std::string_view mode;
    std::size_t rows;
    std::size_t width;
};

constexpr std::array kGeometries{
    Geometry{"wide", 7750, 129},
    Geometry{"narrow", 100000, 1},
    Geometry{"small", 31, 1},
};
constexpr std::size_t kDefaultGenerations = 256;
constexpr std::size_t kSequentialPasses = 128;
constexpr std::size_t kRandomPasses = 128;
constexpr std::size_t kOrdinals = 16384;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

Geometry geometry(std::string_view mode) {
    for (auto fixture : kGeometries) {
        if (fixture.mode == mode) {
            return fixture;
        }
    }
    throw std::invalid_argument("fixture must be wide, narrow or small");
}

std::size_t generation_count(std::string_view input) {
    std::size_t count = 0;
    const auto parsed = std::from_chars(input.begin(), input.end(), count);
    require(parsed.ec == std::errc{} && parsed.ptr == input.end() && count >= 2 && count <= 1024,
            "generation count must be between 2 and 1024");
    return count;
}

#ifdef GLIFISTORE_TYPED_DELTA_PROBE
using Cell = std::int64_t;

DeltaRows empty_delta() {
    return DeltaRows(DeltaRows::Format::bigints);
}

std::span<Cell> append_slot(DeltaRows& rows, std::size_t width) {
    return rows.append_bigints_row(width);
}

std::span<const Cell> borrow(const DeltaRows& rows, std::size_t index) {
    return rows.bigints_at(index);
}

std::int64_t integer(const Cell& value) {
    return value;
}

bool untouched_middle(const Cell& value) {
    return value == 0;
}

void replace_first_cell(DeltaRows& rows, std::size_t index, std::int64_t value) {
    const std::array<std::size_t, 1> columns{0};
    std::array<Value, 1> replacement{value};
    rows.update_row(index, columns, replacement);
}
#else
using Cell = Value;

DeltaRows empty_delta() {
    return {};
}

std::span<Cell> append_slot(DeltaRows& rows, std::size_t width) {
    return rows.append_empty_row(width);
}

std::span<const Cell> borrow(const DeltaRows& rows, std::size_t index) {
    return rows[index];
}

std::int64_t integer(const Cell& value) {
    return std::get<std::int64_t>(value);
}

bool untouched_middle(const Cell& value) {
    return std::holds_alternative<std::monostate>(value);
}

void replace_first_cell(DeltaRows& rows, std::size_t index, std::int64_t value) {
    rows.mutable_at(index).front() = value;
}
#endif

DeltaRows seed(Geometry fixture) {
    auto rows = empty_delta();
    rows.reserve(fixture.rows, fixture.width);
    for (std::size_t index = 0; index < fixture.rows; ++index) {
        auto row = append_slot(rows, fixture.width);
        if (fixture.width > 1) {
            row.back() = static_cast<std::int64_t>(100000 + index);
        }
        row.front() = static_cast<std::int64_t>(index);
    }
    return rows;
}

std::int64_t first_cell(const DeltaRows& rows, std::size_t at) {
    return integer(borrow(rows, at).front());
}

std::int64_t expected_cell(std::size_t index, std::size_t generation, std::size_t left, std::size_t right) {
    if (index == left && generation > 0) {
        const auto last_odd = (generation % 2 == 0) ? generation - 1 : generation;
        return -static_cast<std::int64_t>(last_odd);
    }
    if (index == right && generation >= 2) {
        const auto last_even = generation - generation % 2;
        return -static_cast<std::int64_t>(last_even);
    }
    return static_cast<std::int64_t>(index);
}

void verify_generations(std::span<const DeltaRows> generations, Geometry fixture, std::size_t left,
                        std::size_t right) {
    for (std::size_t version = 0; version < generations.size(); ++version) {
        const auto& rows = generations[version];
        require(rows.size() == fixture.rows && borrow(rows, left).size() == fixture.width,
                "published geometry");
        require(first_cell(rows, left) == expected_cell(left, version, left, right) &&
                    first_cell(rows, right) == expected_cell(right, version, left, right),
                "exact retained values");
        require(first_cell(rows, 0) == 0 &&
                    first_cell(rows, fixture.rows - 1) == static_cast<std::int64_t>(fixture.rows - 1),
                "exact untouched endpoints");
        if (fixture.width > 1) {
            require(integer(borrow(rows, left).back()) == static_cast<std::int64_t>(100000 + left) &&
                        integer(borrow(rows, right).back()) == static_cast<std::int64_t>(100000 + right) &&
                        untouched_middle(borrow(rows, right)[1]),
                    "retained types and unchanged columns");
        }
        if (version == 0) {
            continue;
        }
        const auto& prior = generations[version - 1];
        const auto edited = version % 2 == 0 ? right : left;
        require(borrow(rows, edited).data() != borrow(prior, edited).data(), "edited block must detach");
        if (fixture.mode != "small") {
            const auto elsewhere = edited == left ? right : left;
            require(borrow(rows, 0).data() == borrow(prior, 0).data() &&
                        borrow(rows, elsewhere).data() == borrow(prior, elsewhere).data() &&
                        borrow(rows, fixture.rows - 1).data() == borrow(prior, fixture.rows - 1).data(),
                    "untouched blocks must stay shared");
        }
    }
}

Allocations verify_append() {
    // At width 129 one block owns two rows and each section covers 512 rows.
    // The pinned owner ends halfway through the last block of its second section.
    constexpr auto count = std::size_t{1023};
    auto pending = seed({"append", count, 129});
    const auto retained = pending;
    std::array<Row, 3> input;
    for (std::size_t index = 0; index < input.size(); ++index) {
#ifdef GLIFISTORE_TYPED_DELTA_PROBE
        input[index].values.resize(129, Value{std::int64_t{0}});
#else
        input[index].values.resize(129);
#endif
        input[index].values.front() = static_cast<std::int64_t>(count + index);
    }
    Allocations allocation;
    {
        const CountAllocations count_allocations(allocation);
        pending.append(input);
    }
    require(retained.size() == count && pending.size() == count + input.size(),
            "old visibility ends at the original ordinal");
    for (std::size_t index = 0; index < input.size(); ++index) {
        require(input[index].values.empty(), "successful append consumed input");
        require(first_cell(pending, count + index) == static_cast<std::int64_t>(count + index),
                "append cross-section encounter order");
    }
    require(borrow(pending, 0).data() == borrow(retained, 0).data() &&
                borrow(pending, 511).data() == borrow(retained, 511).data() &&
                borrow(pending, 512).data() == borrow(retained, 512).data() &&
                borrow(pending, count - 1).data() != borrow(retained, count - 1).data() &&
                first_cell(retained, count - 1) == static_cast<std::int64_t>(count - 1) &&
                first_cell(pending, count - 1) == static_cast<std::int64_t>(count - 1),
            "append shares untouched sections and detaches the partial tail");
    return allocation;
}

std::vector<std::size_t> random_ordinals(std::size_t size) {
    std::uint32_t state = 0x7f4a7c15;
    std::vector<std::size_t> indices;
    indices.reserve(kOrdinals);
    for (std::size_t index = 0; index < kOrdinals; ++index) {
        state = state * 1664525U + 1013904223U;
        indices.push_back(state % size);
    }
    return indices;
}

std::uint64_t elapsed_ns(Clock::time_point start, Clock::time_point end) {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
}

struct Lookup {
    std::uint64_t time;
    std::uint64_t digest;
};

Lookup sequential(std::span<const DeltaRows> generations, std::size_t count, std::size_t left,
                  std::size_t right) {
    std::uint64_t digest = 0;
    const auto start = Clock::now();
    for (std::size_t pass = 0; pass < kSequentialPasses; ++pass) {
        const auto& rows = generations[(pass * 37) % generations.size()];
#ifdef GLIFISTORE_TYPED_DELTA_PROBE
        for (std::size_t row = 0; row < count; ++row) {
            digest += static_cast<std::uint64_t>(first_cell(rows, row));
        }
#else
        for (const auto row : rows.view()) {
            digest += static_cast<std::uint64_t>(std::get<std::int64_t>(row.front()));
        }
#endif
    }
    const auto end = Clock::now();
    const auto row_sum = count * (count - 1) / 2;
    std::uint64_t expected = 0;
    for (std::size_t pass = 0; pass < kSequentialPasses; ++pass) {
        const auto version = (pass * 37) % generations.size();
        expected += row_sum - left - right +
                    static_cast<std::uint64_t>(expected_cell(left, version, left, right)) +
                    static_cast<std::uint64_t>(expected_cell(right, version, left, right));
    }
    require(digest == expected, "sequential value digest");
    return {elapsed_ns(start, end), digest};
}

Lookup random_access(std::span<const DeltaRows> generations, std::span<const std::size_t> ordinals,
                     std::size_t left, std::size_t right) {
    std::uint64_t digest = 0;
    const auto start = Clock::now();
    for (std::size_t pass = 0; pass < kRandomPasses; ++pass) {
        const auto& rows = generations[(pass * 19) % generations.size()];
        for (const auto index : ordinals) {
            digest += static_cast<std::uint64_t>(first_cell(rows, index));
        }
    }
    const auto end = Clock::now();
    std::uint64_t ordinal_sum = 0;
    std::size_t left_visits = 0;
    std::size_t right_visits = 0;
    for (const auto index : ordinals) {
        ordinal_sum += index;
        left_visits += index == left;
        right_visits += index == right;
    }
    std::uint64_t expected = 0;
    for (std::size_t pass = 0; pass < kRandomPasses; ++pass) {
        const auto version = (pass * 19) % generations.size();
        expected += ordinal_sum - left * left_visits - right * right_visits +
                    left_visits * static_cast<std::uint64_t>(expected_cell(left, version, left, right)) +
                    right_visits * static_cast<std::uint64_t>(expected_cell(right, version, left, right));
    }
    require(digest == expected, "random value digest");
    return {elapsed_ns(start, end), digest};
}

void run(Geometry fixture, std::size_t count) {
    const auto left = fixture.rows / 4;
    const auto right = fixture.rows - 1 - left;
    const auto source = seed(fixture);
    const auto ordinals = random_ordinals(fixture.rows);
    Allocations shared_only;
    {
        std::vector<DeltaRows> aliases;
        aliases.reserve(count);
        const CountAllocations count_allocations(shared_only);
        for (std::size_t copy = 0; copy < count; ++copy) {
            aliases.push_back(source);
        }
        require(borrow(aliases.back(), left).data() == borrow(source, left).data(),
                "copy-only shares row identity");
    }
    require(shared_only.calls == 0 && shared_only.bytes == 0,
            "an unchanged generation allocated row storage");

    std::vector<DeltaRows> generations;
    generations.reserve(count + 1);
    generations.push_back(source);
    Allocations edits;
    const auto start = Clock::now();
    {
        const CountAllocations count_allocations(edits);
        for (std::size_t next = 1; next <= count; ++next) {
            auto rows = generations.back();
            const auto index = next % 2 == 0 ? right : left;
            replace_first_cell(rows, index, -static_cast<std::int64_t>(next));
            generations.push_back(std::move(rows));
        }
    }
    const auto end = Clock::now();
    verify_generations(generations, fixture, left, right);
    const auto scan = sequential(generations, fixture.rows, left, right);
    const auto random = random_access(generations, ordinals, left, right);
    const auto appended = verify_append();
    std::cout << fixture.mode << ',' << fixture.rows << ',' << fixture.width << ',' << count << ','
              << sizeof(Cell) << ',' << shared_only.calls << ',' << shared_only.bytes << ',' << edits.calls
              << ',' << edits.bytes << ',' << elapsed_ns(start, end) << ','
              << fixture.rows * kSequentialPasses << ',' << scan.time << ','
              << ordinals.size() * kRandomPasses << ',' << random.time << ',' << scan.digest << ','
              << random.digest << ',' << appended.calls << ',' << appended.bytes << '\n';
}

} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 2 || argc == 3, "usage: directory-probe wide|narrow|small [generations]");
        run(geometry(argv[1]), argc == 3 ? generation_count(argv[2]) : kDefaultGenerations);
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
