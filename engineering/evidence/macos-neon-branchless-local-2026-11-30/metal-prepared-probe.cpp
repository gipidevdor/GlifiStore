#include "metal-prepared-reference.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using glifistore::ColumnVector;
using glifistore::Result;
using glifistore::platform::BigintCountThreshold;
using glifistore::platform::MetalBigintCount;
using glifistore::platform::MetalBigintCountTiling;
using glifistore::platform::ReferenceMetalBigintCount;
using Clock = std::chrono::steady_clock;
using Bigints = ColumnVector<const std::int64_t>;

constexpr std::size_t kWidths = 128;
constexpr std::size_t kWarmCalls = 4;
constexpr std::size_t kSamples = 10;

struct Shape {
    std::string_view name;
    std::size_t rows;
    std::size_t left_valid;
    std::size_t right_valid;
    bool bitmap;
};

constexpr std::array kShapes{
    Shape{"tile", 1024, 100, 100, false},          Shape{"tile_tail", 1025, 100, 100, false},
    Shape{"small_sparse", 2049, 50, 50, true},     Shape{"dense", 100000, 100, 100, false},
    Shape{"dense_bitmap", 100000, 100, 100, true}, Shape{"near_dense", 100000, 97, 99, true},
    Shape{"nullable", 100000, 86, 80, true},       Shape{"sparse", 100000, 50, 50, true},
    Shape{"all_invalid", 100000, 0, 50, true},
};

struct Fixture {
    std::vector<std::int64_t> left;
    std::vector<std::int64_t> right;
    std::vector<std::uint64_t> left_bits;
    std::vector<std::uint64_t> right_bits;

    explicit Fixture(const Shape& shape)
        : left(shape.rows), right(shape.rows), left_bits(shape.bitmap ? (shape.rows + 63) / 64 : 0),
          right_bits(left_bits.size()) {
        std::mt19937_64 random{85421};
        for (std::size_t row = 0; row < shape.rows; ++row) {
            left[row] = std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(random()));
            right[row] = std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(random()));
            if (shape.bitmap) {
                const auto bit = std::uint64_t{1} << (row % 64);
                if (random() % 100 < shape.left_valid) {
                    left_bits[row / 64] |= bit;
                }
                if (random() % 100 < shape.right_valid) {
                    right_bits[row / 64] |= bit;
                }
            }
        }
    }
};

bool valid(std::span<const std::uint64_t> bits, std::size_t row) {
    return bits.empty() || ((bits[row / 64] >> (row % 64)) & 1U) != 0;
}

std::int64_t elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

void check(Result<void> outcome) {
    if (!outcome) {
        throw std::runtime_error(outcome.error().message);
    }
}

void measure(ReferenceMetalBigintCount& reference, MetalBigintCount& candidate, std::string_view tiling,
             const Shape& shape, bool candidate_first) {
    const Fixture fixture(shape);
    const Bigints left{fixture.left, fixture.left_bits};
    const Bigints right{fixture.right, fixture.right_bits};
    std::vector<std::size_t> joints;
    joints.reserve(shape.rows);
    for (std::size_t row = 0; row < shape.rows; ++row) {
        if (valid(left.validity, row) && valid(right.validity, row)) {
            joints.push_back(row);
        }
    }
    std::mt19937_64 random{8755};
    for (std::size_t sample = 0; sample < kSamples + 3; ++sample) {
        std::array<BigintCountThreshold, kWidths> bounds;
        std::array<std::uint32_t, kWidths> expected{};
        for (std::size_t index = 0; index < bounds.size(); ++index) {
            bounds[index] = {std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(random())) / 2,
                             std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(random())) / 2};
            for (const auto row : joints) {
                expected[index] +=
                    left.values[row] > bounds[index].left_min && right.values[row] > bounds[index].right_min;
            }
        }
        constexpr std::array<std::size_t, 3> widths{1, 32, 128};
        for (std::size_t i = 0; i < widths.size(); ++i) {
            const auto width = widths[(sample + i) % widths.size()];
            const auto args = std::span{bounds}.first(width);
            const auto timed = [&](auto& count, std::string_view variant) {
                std::array<std::uint32_t, kWidths> actual;
                const auto output = std::span{actual}.first(width);
                const auto start = Clock::now();
                check(count.prepare(left, right));
                const auto prep = elapsed(start);
                std::int64_t first = 0;
                std::int64_t warm = 0;
                for (std::size_t call = 0; call < kWarmCalls + 1; ++call) {
                    std::ranges::fill(output, std::numeric_limits<std::uint32_t>::max());
                    const auto started = Clock::now();
                    check(count.count(args, output));
                    const auto timing = elapsed(started);
                    if (call == 0) {
                        first = timing;
                    } else {
                        warm += timing;
                    }
                    if (!std::ranges::equal(output, std::span{expected}.first(width))) {
                        throw std::runtime_error("predicate result differs");
                    }
                }
                if (sample >= 3) {
                    std::cout << variant << ',' << tiling << ',' << shape.name << ',' << shape.rows << ','
                              << joints.size() << ',' << width << ',' << sample - 3 << ',' << prep << ','
                              << first << ',' << kWarmCalls << ',' << warm << '\n';
                }
            };
            const bool newer_first = ((sample + i) % 2 == 0) == candidate_first;
            if (newer_first) {
                timed(candidate, "candidate");
                timed(reference, "reference");
            } else {
                timed(reference, "reference");
                timed(candidate, "candidate");
            }
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) {
            return 2;
        }
        const bool candidate_first = std::string_view{argv[1]} == "candidate-first";
        const std::array order{candidate_first, !candidate_first};
        std::cout << "variant,tiling,shape,rows,jointly_valid,thresholds,sample,prepare_ns,first_ns,warm_"
                     "calls,warm_ns\n";
        for (const bool four : order) {
            const std::string_view tiling = four ? "four" : "single";
            const auto mode =
                four ? MetalBigintCountTiling::four_thresholds : MetalBigintCountTiling::single_threshold;
            auto open = [&]<typename Owner>(std::string_view variant) -> Owner {
                const auto start = Clock::now();
                auto owner = Owner::open(mode);
                const auto opening = elapsed(start);
                if (!owner) {
                    throw std::runtime_error(owner.error().message);
                }
                std::cerr << "open," << variant << ',' << tiling << ',' << opening << '\n';
                return std::move(*owner);
            };
            auto first = candidate_first ? std::optional{open.operator()<MetalBigintCount>("candidate")}
                                         : std::nullopt;
            auto reference = open.operator()<ReferenceMetalBigintCount>("reference");
            auto candidate = first ? std::move(*first) : open.operator()<MetalBigintCount>("candidate");
            for (const auto& shape : kShapes) {
                measure(reference, candidate, tiling, shape, candidate_first);
            }
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
