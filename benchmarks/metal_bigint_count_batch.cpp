// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "bigint_count_cpu.hpp"
#include "glifistore/error.hpp"
#include "glifistore/types.hpp"
#include "glifistore/vector.hpp"
#include "platform/metal_bigint_count.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

using glifistore::ColumnVector;
using glifistore::Result;
using glifistore::Value;
using glifistore::benchmarks::BigintCountRows;
using glifistore::benchmarks::count_borrowed_bigints;
using glifistore::benchmarks::IndexedBigintCounts;
using glifistore::platform::BigintCountThreshold;
using glifistore::platform::kMaxMetalBigintCountRows;
using glifistore::platform::kMaxMetalBigintCountThresholds;
using glifistore::platform::MetalBigintCount;
using glifistore::platform::MetalBigintCountTiling;
using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::nanoseconds;
static_assert(Clock::is_steady);

constexpr std::size_t kSeed = 82'415;
constexpr std::size_t kThresholdSeed = 40'987;
constexpr std::size_t kBitmapWordBits = 64;
constexpr std::array<std::size_t, 4> kThresholdCounts{1, 8, 32, kMaxMetalBigintCountThresholds};
constexpr std::size_t kWarmUp = 5;
constexpr std::size_t kSamples = 10;

enum class Backend { tagged_scan, typed_scan, packed_scan, index, metal, metal_grouped };
constexpr std::array kBackends{Backend::tagged_scan, Backend::typed_scan, Backend::packed_scan,
                               Backend::index, Backend::metal};
// Opposite positions balance which GPU route runs first as the order rotates.
constexpr std::array kComparisonBackends{Backend::metal,         Backend::tagged_scan, Backend::typed_scan,
                                         Backend::metal_grouped, Backend::packed_scan, Backend::index};

enum class MetalComparison { off, single_first, grouped_first };

/// Names the selected scan, index or GPU count implementation.
std::string_view backend_name(Backend backend) {
    switch (backend) {
    case Backend::tagged_scan:
        return "cpu_tagged_scan";
    case Backend::typed_scan:
        return "cpu_typed_scan";
    case Backend::packed_scan:
        return "cpu_packed_scan";
    case Backend::index:
        return "cpu_index";
    case Backend::metal:
        return "metal";
    case Backend::metal_grouped:
        return "metal_four_thresholds";
    }
}

/// Moves a successful backend result out or throws with its diagnostic.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return *std::move(result);
}

/// Converts elapsed monotonic time to nanoseconds.
Nanoseconds since(Clock::time_point start) noexcept {
    return std::chrono::duration_cast<Nanoseconds>(Clock::now() - start);
}

struct Fixture {
    std::vector<Value> left;
    std::vector<Value> right;
};

/// Reinterprets all generator bits as a signed BIGINT fixture key.
std::int64_t signed_key(std::mt19937_64& generator) {
    return std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(generator()));
}

/// Builds seeded dense or nullable columns and injects signed extrema.
Fixture make_fixture(std::size_t rows, bool nullable) {
    Fixture fixture{std::vector<Value>(rows), std::vector<Value>(rows)};
    std::mt19937_64 generator{kSeed};
    for (std::size_t row = 0; row < rows; ++row) {
        const auto left = signed_key(generator);
        const auto right = signed_key(generator);
        if (!nullable || generator() % 7 != 0) {
            fixture.left[row] = nullable && row % 3 == 0 ? left % 127 : left;
        }
        if (!nullable || generator() % 5 != 0) {
            fixture.right[row] = nullable && row % 3 == 0 ? left % 127 : right;
        }
    }

    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    fixture.left[0] = minimum;
    fixture.right[0] = maximum;
    fixture.left[1] = maximum;
    fixture.right[1] = minimum;
    return fixture;
}

/// Generates seeded paired thresholds and includes signed limit controls.
std::array<BigintCountThreshold, kMaxMetalBigintCountThresholds> make_thresholds(std::mt19937_64& generator,
                                                                                 bool nullable) {
    std::array<BigintCountThreshold, kMaxMetalBigintCountThresholds> thresholds{};
    thresholds[0] = {signed_key(generator) / 2, signed_key(generator) / 2};
    for (std::size_t index = 1; index < thresholds.size(); ++index) {
        const auto left = signed_key(generator);
        const auto right = signed_key(generator);
        if (nullable && index % 4 == 0) {
            thresholds[index] = {left % 127, right % 127};
        } else {
            thresholds[index] = {left, right};
        }
    }
    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    thresholds[thresholds.size() - 3] = {minimum, minimum};
    thresholds[thresholds.size() - 2] = {maximum, minimum};
    thresholds.back() = {minimum, maximum};
    return thresholds;
}

struct PackedColumn {
    std::vector<std::int64_t> values;
    std::vector<std::uint64_t> validity;

    /// Borrows native integer values and their optional validity bitmap.
    ColumnVector<const std::int64_t> view() const noexcept {
        return {values, validity};
    }

    /// Reports the bytes occupied by packed values and validity words.
    std::size_t bytes() const noexcept {
        return values.size() * sizeof(std::int64_t) + validity.size() * sizeof(std::uint64_t);
    }
};

/// Converts tagged values to native integers and a validity bitmap.
PackedColumn pack_tagged(std::span<const Value> source, bool nullable) {
    PackedColumn column;
    column.values.reserve(source.size());
    if (nullable) {
        column.validity.resize(source.size() / kBitmapWordBits + (source.size() % kBitmapWordBits != 0));
    }
    for (std::size_t row = 0; row < source.size(); ++row) {
        const auto* value = std::get_if<std::int64_t>(&source[row]);
        column.values.push_back(value ? *value : 0);
        if (nullable) {
            column.validity[row / kBitmapWordBits] |= static_cast<std::uint64_t>(value != nullptr)
                                                      << (row % kBitmapWordBits);
        }
    }
    return column;
}

/// Counts exact threshold matches by scanning both tagged cells on each row.
void count_tagged(const Fixture& fixture, std::span<const BigintCountThreshold> thresholds,
                  std::span<std::uint32_t> counts) noexcept {
    for (std::size_t query = 0; query < thresholds.size(); ++query) {
        const auto [left_min, right_min] = thresholds[query];
        std::uint32_t total = 0;
        for (std::size_t row = 0; row < fixture.left.size(); ++row) {
            const auto* left = std::get_if<std::int64_t>(&fixture.left[row]);
            const auto* right = std::get_if<std::int64_t>(&fixture.right[row]);
            total += left && right && *left > left_min && *right > right_min;
        }
        counts[query] = total;
    }
}

struct Timing {
    Nanoseconds count;
    std::size_t calls;
};

/// Times the requested number of repeated count calls.
template <typename Operation> Timing measure(std::size_t calls, Operation&& operation) {
    const auto start = Clock::now();
    for (std::size_t call = 0; call < calls; ++call) {
        operation();
    }
    return {since(start), calls};
}

struct Preparation {
    Nanoseconds tagged_pack;
    Nanoseconds typed_prepare;
    Nanoseconds index_build;
    std::size_t prepared_bytes;
};

/// Emits execution, preparation and storage measurements for a verified case.
void report(Backend backend, Timing timing, Preparation preparation, std::size_t rows,
            std::size_t valid_pairs, bool nullable, std::size_t query_count, std::size_t sample,
            std::size_t packed_bytes) {
    std::cout << "{\"operation\":\"count\",\"backend\":\"" << backend_name(backend) << "\",\"rows\":" << rows
              << ",\"valid_pairs\":" << valid_pairs << ",\"nullable\":" << (nullable ? "true" : "false")
              << ",\"thresholds\":" << query_count << ",\"sample\":" << sample
              << ",\"calls\":" << timing.calls << ",\"elapsed_ns\":" << timing.count.count()
              << ",\"tagged_pack_ns\":" << preparation.tagged_pack.count()
              << ",\"typed_prepare_ns\":" << preparation.typed_prepare.count()
              << ",\"index_build_ns\":" << preparation.index_build.count()
              << ",\"tagged_input_bytes\":" << rows * 2 * sizeof(Value)
              << ",\"packed_input_bytes\":" << packed_bytes
              << ",\"prepared_bytes\":" << preparation.prepared_bytes << "}\n";
}

/// Rotates benchmark backends and checks every result against the tagged scalar oracle.
void measure_fixture(MetalBigintCount& native, MetalBigintCount* grouped, std::size_t rows, bool nullable) {
    const auto fixture = make_fixture(rows, nullable);
    const auto backends =
        grouped ? std::span<const Backend>{kComparisonBackends} : std::span<const Backend>{kBackends};
    std::mt19937_64 threshold_generator{kThresholdSeed};
    std::array<std::uint32_t, kMaxMetalBigintCountThresholds> expected{};
    std::array<std::uint32_t, kMaxMetalBigintCountThresholds> counts{};
    for (std::size_t sample = 0; sample < kWarmUp + kSamples; ++sample) {
        const auto thresholds = make_thresholds(threshold_generator, nullable);
        count_tagged(fixture, thresholds, expected);
        const auto pack_start = Clock::now();
        const auto left = pack_tagged(fixture.left, nullable);
        const auto right = pack_tagged(fixture.right, nullable);
        const auto pack_time = since(pack_start);
        const auto packed_bytes = left.bytes() + right.bytes();

        Nanoseconds metal_time{};
        Nanoseconds grouped_time{};
        auto prepare_timed = [&](MetalBigintCount& context) {
            const auto start = Clock::now();
            take(context.prepare(left.view(), right.view()));
            return since(start);
        };
        auto prepare_metal = [&] {
            if (grouped && sample % 2 == 0) {
                grouped_time = prepare_timed(*grouped);
            }
            metal_time = prepare_timed(native);
            if (grouped && sample % 2 != 0) {
                grouped_time = prepare_timed(*grouped);
            }
        };
        if (sample % 2 == 0) {
            prepare_metal();
        }
        const auto scan_start = Clock::now();
        const auto scan = take(BigintCountRows::prepare(left.view(), right.view()));
        const auto scan_time = since(scan_start);
        const auto index_start = Clock::now();
        const auto index = take(IndexedBigintCounts::prepare(scan));
        const auto index_time = since(index_start);
        if (sample % 2 != 0) {
            prepare_metal();
        }

        for (std::size_t scenario = 0; scenario < kThresholdCounts.size(); ++scenario) {
            const auto query_count = kThresholdCounts[(sample + scenario) % kThresholdCounts.size()];
            const auto queries = std::span{thresholds}.first(query_count);
            const auto output = std::span{counts}.first(query_count);
            for (std::size_t slot = 0; slot < backends.size(); ++slot) {
                const auto backend = backends[(sample + slot) % backends.size()];
                std::ranges::fill(output, std::numeric_limits<std::uint32_t>::max());
                Timing timing{};
                Preparation preparation{};
                switch (backend) {
                case Backend::tagged_scan:
                    timing = measure(1, [&] { count_tagged(fixture, queries, output); });
                    break;
                case Backend::typed_scan:
                    timing = measure(
                        3, [&] { take(count_borrowed_bigints(left.view(), right.view(), queries, output)); });
                    preparation = {pack_time, {}, {}, 0};
                    break;
                case Backend::packed_scan:
                    timing = measure(3, [&] { take(scan.count(queries, output)); });
                    preparation = {pack_time, scan_time, {}, scan.storage_bytes()};
                    break;
                case Backend::index:
                    timing = measure(32, [&] { take(index.count(queries, output)); });
                    preparation = {pack_time, scan_time, index_time, index.storage_bytes()};
                    break;
                case Backend::metal:
                    timing = measure(1, [&] { take(native.count(queries, output)); });
                    preparation = {pack_time, metal_time, {}, native.storage_bytes()};
                    break;
                case Backend::metal_grouped:
                    timing = measure(1, [&] { take(grouped->count(queries, output)); });
                    preparation = {pack_time, grouped_time, {}, grouped->storage_bytes()};
                    break;
                }
                if (!std::ranges::equal(output, std::span{expected}.first(query_count))) {
                    throw std::runtime_error("BIGINT fused count mismatch for " +
                                             std::string(backend_name(backend)));
                }
                if (sample >= kWarmUp) {
                    report(backend, timing, preparation, rows, scan.size(), nullable, query_count,
                           sample - kWarmUp, packed_bytes);
                }
            }
        }
    }
}

/// Measures GPU-only pipeline creation separately from preparation and counting.
MetalBigintCount open_timed(MetalBigintCountTiling tiling) {
    const auto start = Clock::now();
    auto native =
        take(MetalBigintCount::open(tiling, glifistore::platform::MetalBigintCountPlacement::gpu_only));
    const auto setup = since(start);
    const auto backend =
        tiling == MetalBigintCountTiling::single_threshold ? Backend::metal : Backend::metal_grouped;
    std::cout << "{\"operation\":\"setup\",\"backend\":\"" << backend_name(backend)
              << "\",\"elapsed_ns\":" << setup.count() << "}\n";
    return native;
}

/// Builds the requested GPU tilings and measures dense and nullable fixture sizes.
void run(MetalComparison compare) {
    std::optional<MetalBigintCount> grouped;
    if (compare == MetalComparison::grouped_first) {
        grouped.emplace(open_timed(MetalBigintCountTiling::four_thresholds));
    }
    auto native = open_timed(MetalBigintCountTiling::single_threshold);
    if (compare == MetalComparison::single_first) {
        grouped.emplace(open_timed(MetalBigintCountTiling::four_thresholds));
    }
    for (const auto rows : {std::size_t{1'024}, std::size_t{32'768}, kMaxMetalBigintCountRows}) {
        measure_fixture(native, grouped ? &*grouped : nullptr, rows, false);
        measure_fixture(native, grouped ? &*grouped : nullptr, rows, true);
    }
}

} // namespace

/// Parses the GPU comparison order and runs the benchmark matrix.
int main(int argc, char* argv[]) {
    try {
        if (argc == 1) {
            run(MetalComparison::off);
        } else if (argc == 2 && std::string_view{argv[1]} == "--compare-tiling") {
            run(MetalComparison::single_first);
        } else if (argc == 2 && std::string_view{argv[1]} == "--compare-tiling=grouped-first") {
            run(MetalComparison::grouped_first);
        } else {
            std::cerr
                << "usage: glifistore_metal_bigint_count_benchmark [--compare-tiling[=grouped-first]]\n";
            return 2;
        }
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
