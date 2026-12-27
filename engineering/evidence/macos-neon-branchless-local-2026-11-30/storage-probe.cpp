#include "storage/index/branch_page.hpp"
#include "storage/index/leaf_page.hpp"
#include "storage/record/row_record_page.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace glifistore::storage::detail;

namespace {

using Clock = std::chrono::steady_clock;

void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("storage benchmark witness differs from the independent oracle");
    }
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void success(glifistore::Result<void> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
}

struct Key {
    std::array<std::byte, 32> bytes{};
    std::size_t size = 0;

    [[nodiscard]] IndexKey view() const noexcept {
        return std::span{bytes}.first(size);
    }
};

Key make_key(std::size_t ordinal, std::size_t width, bool little_endian) {
    Key key;
    key.size = width == 0 ? 8 + ordinal % 24 : width;
    const auto prefix = std::min(key.size, std::size_t{8});
    for (std::size_t i = 0; i < prefix; ++i) {
        key.bytes[little_endian ? i : prefix - i - 1] = static_cast<std::byte>(ordinal & 0xffU);
        ordinal >>= 8;
    }
    return key;
}

bool less(IndexKey left, IndexKey right) {
    const auto common = std::min(left.size(), right.size());
    for (std::size_t i = 0; i < common; ++i) {
        if (left[i] != right[i]) {
            return std::to_integer<unsigned>(left[i]) < std::to_integer<unsigned>(right[i]);
        }
    }
    return left.size() < right.size();
}

template <typename Operation>
std::int64_t elapsed(std::size_t repetitions, std::uint64_t expected, Operation operation) {
    require(operation() == expected);
    const auto begin = Clock::now();
    std::uint64_t checksum = 0;
    for (std::size_t repetition = 0; repetition < repetitions; ++repetition) {
        checksum += operation();
    }
    const auto duration = Clock::now() - begin;
    require(checksum == expected * repetitions);
    return std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
}

void index(std::size_t bytes, std::size_t entries, std::size_t width, bool random,
           bool little_endian = false) {
    std::vector<std::byte> leaf_page(bytes);
    std::vector<std::byte> branch_page(bytes);
    std::vector<Key> stored;
    stored.reserve(entries);
    std::vector<BranchSeparator> separators;
    separators.reserve(entries);
    success(initialize_index_leaf(leaf_page));
    for (std::size_t i = 0; i < entries; ++i) {
        stored.push_back(make_key(2 * i + 1, width, little_endian));
    }
    std::ranges::sort(stored, less, &Key::view);
    for (std::size_t i = 0; i < entries; ++i) {
        const auto key = stored[i].view();
        success(insert_index_leaf(leaf_page, {key, i + 2}));
        separators.push_back({key, i + 2});
    }
    success(build_index_branch(branch_page, 1, separators));
    const auto leaf = take(IndexLeafView::open(leaf_page));
    const auto branch = take(IndexBranchView::open(branch_page));

    constexpr std::size_t kQueries = 8192;
    constexpr std::size_t kRepetitions = 16;
    std::vector<Key> queries;
    queries.reserve(kQueries);
    std::uint64_t random_state = 0xdcb176a31e8f2c4ULL;
    std::uint64_t oracle_ordinals = 0;
    std::uint64_t oracle_children = 0;
    std::uint64_t oracle_records = 0;
    for (std::size_t i = 0; i < kQueries; ++i) {
        random_state ^= random_state << 13;
        random_state ^= random_state >> 7;
        random_state ^= random_state << 17;
        const auto query_order = random ? random_state : i;
        queries.push_back(make_key(query_order % (2 * entries + 1), width, little_endian));
        const auto query = queries.back().view();
        const auto lower = std::ranges::lower_bound(stored, query, less, &Key::view);
        const auto upper = std::ranges::upper_bound(stored, query, less, &Key::view);
        const auto ordinal = static_cast<std::size_t>(lower - stored.begin());
        const auto child = static_cast<std::size_t>(upper - stored.begin()) + 1;
        const auto record = lower == upper ? 0 : ordinal + 2;
        require(leaf.lower_bound(query) == ordinal && branch.child_for(query) == child &&
                leaf.find(query).value_or(0) == record);
        oracle_ordinals += ordinal;
        oracle_children += child;
        oracle_records += record;
    }
    const auto leaf_ns = elapsed(kRepetitions, oracle_ordinals, [&] {
        std::uint64_t sum = 0;
        for (const auto& query : queries) {
            sum += leaf.lower_bound(query.view());
        }
        return sum;
    });
    const auto branch_ns = elapsed(kRepetitions, oracle_children, [&] {
        std::uint64_t sum = 0;
        for (const auto& query : queries) {
            sum += branch.child_for(query.view());
        }
        return sum;
    });
    const auto record_ns = elapsed(kRepetitions, oracle_records, [&] {
        std::uint64_t sum = 0;
        for (const auto& query : queries) {
            sum += leaf.find(query.view()).value_or(0);
        }
        return sum;
    });
    for (const auto& [name, latency] :
         {std::pair{"lower-bound", leaf_ns}, std::pair{"branch", branch_ns}, std::pair{"find", record_ns}}) {
        std::cout << name << ',' << bytes << ',' << entries << ',' << width << ','
                  << (little_endian ? "le" : "be") << ',' << (random ? "random" : "ordered") << ','
                  << kQueries * kRepetitions << ',' << latency << '\n';
    }
}

void row(std::size_t bytes, std::size_t occupied) {
    std::vector<std::byte> page(bytes);
    std::array<std::byte, 24> record{};
    record.front() = std::byte{0xae};
    success(initialize_row_record_page(page));
    for (std::size_t i = 0; i < occupied; ++i) {
        require(take(insert_row_record(page, record)) == i + 1);
    }
    const auto view = take(RowRecordPageView::open(page));
    const auto expected = bytes - 8 - occupied * (4 + record.size());
    require(view.can_insert_record(expected - 4) && !view.can_insert_record(expected - 3));
    require(occupied == 0 || std::ranges::equal(*view.find(1), record));
    constexpr std::size_t kIterations = 8192;
    const auto latency = elapsed(kIterations, occupied + 1,
                                 [&] { return take(RowRecordPageView::open(page)).slot_count() + 1; });
    std::cout << "record," << bytes << ',' << occupied << ",24,bytes,valid," << kIterations << ',' << latency
              << '\n';
}

} // namespace

int main() {
    try {
        for (const bool random : {false, true}) {
            index(4096, 8, 8, random);
            index(4096, 127, 8, random);
            index(16384, 512, 8, random);
            index(16384, 512, 8, random, true);
            index(16384, 512, 2, random);
            index(32768, 512, 0, random);
        }
        for (const std::size_t bytes : {4096U, 16384U, 32768U}) {
            row(bytes, 0);
            row(bytes, 16);
        }
        row(16384, 512);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
