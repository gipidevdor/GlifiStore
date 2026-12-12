// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "platform/benchmark_resident_memory.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using glifistore::Decimal;
using glifistore::Result;
using glifistore::Row;
using glifistore::SqlType;
using glifistore::detail::CatalogState;
using glifistore::detail::DeltaRows;
using Clock = std::chrono::steady_clock;

constexpr std::size_t kRows = 32'768;
constexpr std::size_t kRun = 512;
constexpr std::size_t kSamples = 8;
constexpr std::string_view kPrefix = "composite-shared-tenant-prefix/";
constexpr std::size_t kTextBytes = kPrefix.size() + 5;
constexpr auto kGeneration = 35;

enum class Sequence { ordered, reversed_runs, random };

struct Shape {
    std::string_view name;
    Sequence sequence;
    bool packed;
};

constexpr std::array kShapes{
    Shape{"ordered-native", Sequence::ordered, true},    Shape{"runs-native", Sequence::reversed_runs, true},
    Shape{"random-native", Sequence::random, true},      Shape{"ordered-boxed", Sequence::ordered, false},
    Shape{"runs-boxed", Sequence::reversed_runs, false}, Shape{"random-boxed", Sequence::random, false},
};

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template <class T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

/// Use a fixed integer generator so the disordered fixture is independent of the standard library.
std::uint64_t next_word(std::uint64_t& state) noexcept {
    state += 0x9e3779b97f4a7c15ULL;
    auto word = state;
    word = (word ^ (word >> 30)) * 0xbf58476d1ce4e5b9ULL;
    word = (word ^ (word >> 27)) * 0x94d049bb133111ebULL;
    return word ^ (word >> 31);
}

/// Map physical encounter positions to one unique, deterministic tuple identity.
std::vector<std::uint32_t> encounter(Sequence sequence) {
    static_assert(kRows % kRun == 0);
    std::vector<std::uint32_t> keys(kRows);
    std::iota(keys.begin(), keys.end(), std::uint32_t{0});
    if (sequence == Sequence::reversed_runs) {
        for (std::size_t row = 0; row < kRows; ++row) {
            keys[row] = static_cast<std::uint32_t>((kRows / kRun - 1 - row / kRun) * kRun + row % kRun);
        }
    } else if (sequence == Sequence::random) {
        std::uint64_t state = 0x14e3c9babc1244f1ULL;
        for (std::size_t end = keys.size(); end > 1; --end) {
            const auto other = static_cast<std::size_t>(next_word(state) % end);
            std::swap(keys[end - 1], keys[other]);
        }
    }
    return keys;
}

/// Generate a fixed-width collated TEXT leader shared by sixteen succeeding decimal components.
std::array<char, kTextBytes> text_leader(std::uint32_t key) {
    std::array<char, kTextBytes> bytes;
    const auto digits = std::ranges::copy(kPrefix, bytes.begin()).out;
    const auto result = std::to_chars(digits, bytes.end(), 10'000U + key / 16);
    require(result.ec == std::errc{} && result.ptr == bytes.end(), "TEXT leader length");
    return bytes;
}

std::int64_t secondary(std::uint32_t key) noexcept {
    return static_cast<std::int64_t>(key) - static_cast<std::int64_t>(kRows / 2);
}

std::int64_t payload(std::uint32_t key, std::size_t row) noexcept {
    return 17 * static_cast<std::int64_t>(key) - 7 * static_cast<std::int64_t>(row);
}

/// Prepare the owning input once per process, outside the encoder measurement.
CatalogState fixture(const Shape& shape, std::span<const std::uint32_t> keys) {
    CatalogState source;
    source.generation = kGeneration;
    auto& table = source.tables["typed-keys"];
    glifistore::Column member{"secondary", shape.packed ? SqlType::bigint : SqlType::decimal, false, false};
    if (!shape.packed) {
        member.decimal_precision = 12;
        member.decimal_scale = 2;
    }
    table.columns = {std::move(member),
                     {"leader", shape.packed ? SqlType::bigint : SqlType::text, false, false},
                     {"payload", SqlType::bigint, false, false}};
    table.primary_key_columns = {1, 0};
    table.delta = DeltaRows(DeltaRows::format_for_schema(table.columns));
    table.delta.reserve(keys.size(), table.columns.size());
    for (std::size_t row = 0; row < keys.size(); ++row) {
        const auto key = keys[row];
        if (shape.packed) {
            table.delta.push_back(
                Row{{secondary(key), static_cast<std::int64_t>(key / 16), payload(key, row)}});
        } else {
            const auto text = text_leader(key);
            table.delta.push_back(Row{{take(Decimal::from_parts(secondary(key), 2)),
                                       std::string(text.data(), text.size()), payload(key, row)}});
        }
    }
    return source;
}

/// Compare each reopened component with an independent encounter position and typed identity.
void verify(const CatalogState& decoded, const Shape& shape, std::span<const std::uint32_t> keys) {
    require(decoded.generation == kGeneration && decoded.tables.size() == 1, "decoded catalog identity");
    const auto& table = decoded.tables.at("typed-keys");
    const auto& delta = table.delta;
    require(!table.base && delta.size() == keys.size() && table.columns.size() == 3 &&
                delta.stores_bigints() == shape.packed &&
                std::ranges::equal(table.primary_key_columns, std::array<std::size_t, 2>{1, 0}),
            "decoded typed key shape");
    for (std::size_t row = 0; row < keys.size(); ++row) {
        const auto key = keys[row];
        if (shape.packed) {
            const auto cells = delta.bigints_at(row);
            require(cells.size() == 3 && cells[0] == secondary(key) &&
                        cells[1] == static_cast<std::int64_t>(key / 16) && cells[2] == payload(key, row),
                    "decoded native tuple or payload");
        } else {
            const auto cells = delta[row];
            require(cells.size() == 3, "decoded boxed row width");
            const auto text = text_leader(key);
            const auto* leader = std::get_if<std::string>(&cells[1]);
            const auto* member = std::get_if<Decimal>(&cells[0]);
            const auto* value = std::get_if<std::int64_t>(&cells[2]);
            require(leader && *leader == std::string_view(text.data(), text.size()) && member &&
                        member->coefficient() == secondary(key) && member->scale() == 2 && value &&
                        *value == payload(key, row),
                    "decoded boxed tuple or payload");
        }
    }
}

std::vector<std::byte> read_fixture(const char* path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    require(input.good(), "open canonical fixture");
    const auto length = static_cast<std::streamoff>(input.tellg());
    require(length > 0 && length <= 8 * 1024 * 1024, "bounded canonical fixture");
    std::vector<std::byte> bytes(static_cast<std::size_t>(length));
    input.seekg(0);
    require(static_cast<bool>(input.read(reinterpret_cast<char*>(bytes.data()), length)),
            "read complete canonical fixture");
    return bytes;
}

void write_fixture(const char* path, std::span<const std::byte> bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    require(static_cast<bool>(output.write(reinterpret_cast<const char*>(bytes.data()),
                                           static_cast<std::streamsize>(bytes.size()))),
            "write complete canonical fixture");
    output.close();
    require(output.good(), "close canonical fixture");
}

std::uint64_t digest(std::span<const std::byte> bytes) noexcept {
    std::uint64_t code = 0xcbf29ce484222325ULL;
    for (const auto byte : bytes) {
        code = (code ^ std::to_integer<std::uint8_t>(byte)) * 0x100000001b3ULL;
    }
    return code;
}

/// Record first-call memory separately from warmed timing with an exact oracle outside each interval.
template <class Run, class Verify>
void observe(std::span<const std::byte> fixture_bytes, Run&& run, Verify&& verify_result) {
    std::array<std::int64_t, kSamples> samples{};
    const auto initial = take(glifistore::platform::benchmark_resident_memory());
    std::uint64_t first_peak = 0;
    for (std::size_t sample = 0; sample < samples.size(); ++sample) {
        const auto started = Clock::now();
        auto result = run();
        const auto elapsed = Clock::now() - started;
        samples[sample] = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
        if (sample == 0) {
            first_peak = take(glifistore::platform::benchmark_resident_memory()).peak_bytes;
        }
        verify_result(take(std::move(result)));
    }
    const auto final = take(glifistore::platform::benchmark_resident_memory());
    std::cout << kRows << ',' << fixture_bytes.size() << ',' << std::hex << digest(fixture_bytes) << std::dec
              << ',' << initial.current_bytes << ',' << first_peak << ',' << final.peak_bytes;
    for (const auto elapsed : samples) {
        require(elapsed > 0, "codec sample resolution");
        std::cout << ',' << elapsed;
    }
    std::cout << '\n';
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 4, "usage: composite_codec_probe SHAPE fixture|encode|decode PATH");
    const auto shape = std::ranges::find(kShapes, std::string_view(argv[1]), &Shape::name);
    require(shape != kShapes.end(), "invalid codec shape");
    const std::string_view operation(argv[2]);
    const auto keys = encounter(shape->sequence);
    if (operation == "fixture") {
        const auto encoded = take(glifistore::detail::encode_catalog(fixture(*shape, keys)));
        verify(take(glifistore::detail::decode_catalog(encoded)), *shape, keys);
        write_fixture(argv[3], encoded);
        return 0;
    }
    require(operation == "encode" || operation == "decode", "invalid codec operation");
    const auto bytes = read_fixture(argv[3]);
    if (operation == "encode") {
        auto state = fixture(*shape, keys);
        observe(
            bytes, [&] { return glifistore::detail::encode_indexed_catalog(state, bytes.size()); },
            [&](const auto& encoded) {
                require(encoded == bytes, "encoder produced a different canonical payload");
            });
    } else {
        observe(
            bytes, [&] { return glifistore::detail::decode_catalog(bytes); },
            [&](const auto& decoded) { verify(decoded, *shape, keys); });
    }
    return 0;
} catch (const std::exception& failure) {

    std::cerr << failure.what() << '\n';
    return 1;
}
