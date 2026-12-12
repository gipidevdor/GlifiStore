#include "core/state.hpp"
#include "glifistore/core/codec.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

using namespace glifistore;
using namespace glifistore::detail;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

int main(int argc, char** argv) try {
    if (argc != 4 && argc != 5) {
        std::abort();
    }
    constexpr std::size_t rows = 60'000;
    const auto kind = std::string_view(argv[1]);
    const bool late_disorder = std::string_view(argv[2]) == "late";
    const bool decode = std::string_view(argv[3]) == "decode";
    const auto type = kind == "date" ? SqlType::date : kind == "text" ? SqlType::text : SqlType::bigint;
    const auto key = [type, late_disorder](std::size_t row) -> Value {
        if (late_disorder && row >= rows - 2) {
            row = 2 * rows - 3 - row;
        }
        if (type == SqlType::date) {
            return take(Date::from_days(static_cast<std::int32_t>(row)));
        }
        if (type == SqlType::text) {
            auto text = std::to_string(100'000 + row);
            text.append(122, 'x');
            return text;
        }
        return static_cast<std::int64_t>(row);
    };
    CatalogState source;
    auto& table = source.tables["keys"];
    table.columns = {{"key", type, true, false}, {"flag", SqlType::boolean, false, false}};
    auto segment = std::make_shared<ColumnSegment>();
    segment->row_count = rows / 2;
    segment->columns.resize(table.columns.size());
    segment->columns[0].reserve(segment->row_count);
    segment->columns[1].reserve(segment->row_count);
    for (std::size_t row = 0; row < segment->row_count; ++row) {
        segment->columns[0].push_back(key(row));
        segment->columns[1].emplace_back(false);
    }
    table.base = std::move(segment);
    for (std::size_t row = table.base->row_count; row < rows; ++row) {
        table.delta.push_back(Row{{key(row), true}});
    }

    const auto bytes = take(encode_catalog(source));
    const auto check = [&](const CatalogState& value) {
        const auto& decoded = value.tables.at("keys");
        if (!decoded.base || decoded.base->row_count != rows / 2 || decoded.delta.size() != rows / 2 ||
            decoded.base->columns[0] != table.base->columns[0]) {
            throw std::runtime_error("reopened catalog base differs");
        }
        for (std::size_t row = 0; row < decoded.delta.size(); ++row) {
            if (!std::ranges::equal(decoded.delta[row], table.delta[row])) {
                throw std::runtime_error("reopened catalog delta differs");
            }
        }
        if (take(encode_catalog(value)) != bytes) {
            throw std::runtime_error("reencoded bytes differ");
        }
    };
    check(take(decode_catalog(bytes)));
    if (argc == 5) {
        std::ofstream output(argv[4], std::ios::binary);
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        output.close();
        return 0;
    }

    std::array<double, 9> timings{};
    for (auto& sample : timings) {
        const auto first = std::chrono::steady_clock::now();
        if (decode) {
            auto next = take(decode_catalog(bytes));
            const auto used = std::chrono::steady_clock::now();
            sample = std::chrono::duration<double, std::milli>(used - first).count();
            if (next.tables.at("keys").delta[rows / 2 - 1][0] != key(rows - 1)) {
                throw std::runtime_error("delta endpoint differs");
            }
        } else {
            const auto count = take(validate_catalog(source));
            const auto used = std::chrono::steady_clock::now();
            sample = std::chrono::duration<double, std::milli>(used - first).count();
            if (count != bytes.size()) {
                throw std::runtime_error("canonical extent differs");
            }
        }
    }
    std::ranges::sort(timings);
    struct rusage usage {};
    if (getrusage(RUSAGE_SELF, &usage) != 0) {
        std::abort();
    }
    std::printf("%.6f,%ld,%zu,%u\n", timings[4], usage.ru_maxrss, bytes.size(), core::crc32c(bytes));
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
