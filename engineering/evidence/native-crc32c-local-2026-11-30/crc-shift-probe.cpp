#include "glifistore/core/codec.hpp"
#include "storage/snapshot_checksum.hpp"

#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <random>
#include <utility>

namespace {

using Table = std::array<std::uint32_t, 32>;
constexpr std::size_t kMaxSuffix = 64 * 1024 * 1024;
// Include all size_t powers for the additional large-count verification.
constexpr std::size_t kPowers = std::numeric_limits<std::size_t>::digits;
using glifistore::storage::detail::storage_crc32c_advance_zeroes;

constexpr std::uint32_t baseline_transform(const Table& transform, std::uint32_t state) noexcept {
    std::uint32_t result = 0;
    for (std::size_t bit = 0; state != 0; ++bit, state >>= 1) {
        if ((state & 1U) != 0) {
            result ^= transform[bit];
        }
    }
    return result;
}

consteval auto baseline_powers() {
    std::array<Table, kPowers> powers{};
    for (std::size_t bit = 0; bit < powers.front().size(); ++bit) {
        powers.front()[bit] = glifistore::core::detail::crc32c_step(std::uint32_t{1} << bit, 0);
    }
    for (std::size_t exponent = 1; exponent < powers.size(); ++exponent) {
        const auto& previous = powers[exponent - 1];
        for (std::size_t bit = 0; bit < previous.size(); ++bit) {
            powers[exponent][bit] = baseline_transform(previous, previous[bit]);
        }
    }
    return powers;
}

constexpr auto kBaselinePowers = baseline_powers();

[[gnu::noinline]] std::uint32_t baseline(std::uint32_t state, std::size_t suffix) noexcept {
    for (std::size_t bit = 0; suffix != 0; ++bit, suffix >>= 1) {
        if ((suffix & 1U) != 0) {
            state = baseline_transform(kBaselinePowers[bit], state);
        }
    }
    return state;
}

using Entry = std::pair<std::uint32_t, std::size_t>;

template <typename Transform> std::uint64_t run(const std::array<Entry, 4096>& values, Transform transform) {
    std::uint64_t hash = 0;
    for (unsigned repeat = 0; repeat < 32; ++repeat) {
        for (const auto& [state, suffix] : values) {
            hash += transform(state, suffix);
        }
    }
    return hash;
}

} // namespace

int main(int argc, char**) {
    std::mt19937_64 random{420};
    for (unsigned index = 0; index < 4096; ++index) {
        const auto state = static_cast<std::uint32_t>(random());
        const auto suffix = static_cast<std::size_t>(random());
        if (storage_crc32c_advance_zeroes(state, suffix) != baseline(state, suffix)) {
            std::fprintf(stderr, "mismatch at %zu\n", suffix);
            return 1;
        }
    }
    const auto maximum = std::numeric_limits<std::size_t>::max();
    for (const auto state : {0U, 1U, 0x80000000U, 0xffffffffU}) {
        if (storage_crc32c_advance_zeroes(state, maximum) != baseline(state, maximum)) {
            return 1;
        }
    }
    if (argc > 1) {
        std::puts("4096 full-width random counts and four maximum-count states matched the scalar matrix");
        return 0;
    }
    std::puts("fixture,pair,variant,ns_per_transform,digest");
    for (int kind = 0; kind < 3; ++kind) {
        std::array<Entry, 4096> values{};
        for (auto& [state, suffix] : values) {
            state = static_cast<std::uint32_t>(random());
            if (kind == 0) {
                suffix = random() % (kMaxSuffix + 1);
            } else if (kind == 1) {
                suffix = (random() % (kMaxSuffix / 16384 + 1)) * 16384;
            } else {
                suffix = random() % 128;
            }
            if (storage_crc32c_advance_zeroes(state, suffix) != baseline(state, suffix)) {
                std::fprintf(stderr, "mismatch at %zu\n", suffix);
                return 1;
            }
        }
        const auto expected = run(values, storage_crc32c_advance_zeroes);
        for (unsigned pair = 0; pair < 6; ++pair) {
            for (unsigned col = 0; col < 2; ++col) {
                const auto variant = (col + pair) % 2;
                const auto start = std::chrono::steady_clock::now();
                const auto digest =
                    variant == 0 ? run(values, baseline) : run(values, storage_crc32c_advance_zeroes);
                const auto elapsed =
                    std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start)
                        .count();
                if (digest != expected) {
                    return 2;
                }
                constexpr std::array names{"general_64mib", "page_16kib_aligned", "short_127"};
                std::printf("%s,%u,%s,%.3f,%llu\n", names[static_cast<std::size_t>(kind)], pair + 1,
                            variant == 0 ? "matrix" : "native", elapsed / (values.size() * 32), digest);
            }
        }
    }
}
