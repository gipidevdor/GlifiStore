#include "core/state.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace glifistore;
using namespace glifistore::detail;

template <class T> T take(Result<T> result) {
    if (!result) {
        std::cerr << result.error().message << '\n';
        std::exit(1);
    }
    return std::move(*result);
}

template <class F> auto elapsed(F run) {
    const auto start = std::chrono::steady_clock::now();
    run();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start)
        .count();
}

int main(int argc, char** argv) {
    if (argc != 4) {
        return 2;
    }
    const auto count = static_cast<std::size_t>(std::stoul(argv[1]));
    const std::string_view type(argv[2]);
    const std::string_view order(argv[3]);
    const bool text = type == "text";
    std::vector<std::size_t> keys(count);
    std::iota(keys.begin(), keys.end(), std::size_t{0});
    if (order == "late") {
        std::iter_swap(keys.end() - 2, keys.end() - 1);
    } else if (order == "shuffled") {
        std::mt19937 generator(1723);
        std::shuffle(keys.begin(), keys.end(), generator);
    }
    CatalogState state;
    auto& table = state.tables["fixture"];
    table.columns = {{"key", text ? SqlType::text : SqlType::bigint, true, false},
                     {"flag", SqlType::boolean, false, false}};
    auto segment = std::make_shared<ColumnSegment>();
    segment->row_count = count * 2 / 3;
    segment->columns.resize(table.columns.size());
    for (std::size_t row = 0; row < count; ++row) {
        auto key = text ? Value{"catalog-fixture-prefix-" + std::to_string(keys[row] + 100000)}
                        : Value{static_cast<std::int64_t>(keys[row])};
        const auto flag = (row % 2 == 0);
        if (row < segment->row_count) {
            segment->columns[0].push_back(std::move(key));
            segment->columns[1].push_back(flag);
        } else {
            table.delta.push_back(Row{{std::move(key), flag}});
        }
    }
    table.base = std::move(segment);
    const auto encoded = take(encode_catalog(state));
    const auto checked = take(decode_catalog(encoded));
    if (take(encode_catalog(checked)) != encoded || take(validate_catalog(checked)) != encoded.size()) {
        return 3;
    }
    std::uint64_t digest = 14695981039346656037ULL;
    for (const auto byte : encoded) {
        digest = (digest ^ std::to_integer<unsigned>(byte)) * 1099511628211ULL;
    }
    std::cout << "bytes,digest,count_ns,encode_ns,decode_ns\n";
    for (unsigned sample = 0; sample < 13; ++sample) {
        std::size_t size = 0;
        std::vector<std::byte> output;
        CatalogState decoded;
        const auto count_ns = elapsed([&] { size = take(validate_catalog(state)); });
        const auto encode_ns = elapsed([&] { output = take(encode_catalog(state)); });
        const auto decode_ns = elapsed([&] { decoded = take(decode_catalog(encoded)); });
        if (size != encoded.size() || output != encoded ||
            decoded.tables.at("fixture").delta.size() != table.delta.size()) {
            return 4;
        }
        std::cout << size << ',' << digest << ',' << count_ns << ',' << encode_ns << ',' << decode_ns << '\n';
    }
}
