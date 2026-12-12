#include "core/state.hpp"
#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace glifistore;
using namespace glifistore::detail;
using Clock = std::chrono::steady_clock;

namespace {

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void require(bool accepted, std::string_view message) {
    if (!accepted) {
        throw std::runtime_error(std::string(message));
    }
}

void blocked_value_catalog_reopen() {
    using namespace glifistore;
    using namespace glifistore::detail;

    constexpr std::size_t row_count = 2 * DeltaRows::kRowsPerBlock + 1;
    constexpr std::size_t duplicate_row = DeltaRows::kRowsPerBlock + 2;
    constexpr std::size_t width = 2;
    const auto key = [](std::size_t row) -> std::int64_t {
        if (row == 0) {
            return std::numeric_limits<std::int64_t>::min();
        }
        if (row + 1 == row_count) {
            return std::numeric_limits<std::int64_t>::max();
        }
        if (row == DeltaRows::kRowsPerBlock) {
            return static_cast<std::int64_t>(row + 1);
        }
        if (row == DeltaRows::kRowsPerBlock + 1) {
            return static_cast<std::int64_t>(row - 1);
        }
        return static_cast<std::int64_t>(row);
    };

    for (std::size_t primary = 0; primary < width; ++primary) {
        CatalogState state;
        auto& table = state.tables["keyed"];
        table.columns = {{"a", SqlType::bigint, primary == 0, false},
                         {"b", SqlType::bigint, primary == 1, false}};
        for (std::size_t row = 0; row < row_count; ++row) {
            const auto cells = table.delta.append_empty_row(width);
            cells[primary] = key(row);
            cells[1 - primary] = -static_cast<std::int64_t>(row);
        }
        const auto bytes = take(encode_catalog(state));
        const auto reopened = take(decode_catalog(bytes));
        const auto& delta = reopened.tables.at("keyed").delta;
        require(delta.size() == row_count && take(encode_catalog(reopened)) == bytes,
                "reopen retains the Value representation and canonical bytes");
        for (std::size_t row = 0; row < row_count; ++row) {
            require(std::ranges::equal(delta[row], table.delta[row]),
                    "reopen retains the first block, inversion and partial tail");
        }
        const auto row_begin = bytes.size() - (row_count - duplicate_row) * width * kCatalogBigintCellBytes;
        const auto key_tag = row_begin + primary * kCatalogBigintCellBytes;
        const auto value_tag = row_begin + (1 - primary) * kCatalogBigintCellBytes;
        auto malformed = bytes;
        require(core::write_le<std::uint64_t>(malformed, key_tag + kCatalogValueTagBytes,
                                              std::bit_cast<std::uint64_t>(key(0)))
                    .has_value(),
                "write a duplicate of the first key after the inversion");
        malformed[value_tag] = std::byte{4};
        malformed[value_tag + kCatalogValueTagBytes] = std::byte{2};
        const auto rejected = decode_catalog(malformed);
        require(!rejected && rejected.error().code == ErrorCode::corruption &&
                    rejected.error().message ==
                        (primary == 0 ? "duplicate persisted PRIMARY KEY" : "invalid persisted BOOLEAN"),
                "same-row competing failures follow cell order across a block boundary");
    }
}

} // namespace

int main() {
    blocked_value_catalog_reopen();
    std::cout << "Value-delta checks passed in both same-row orders.\n";
}
