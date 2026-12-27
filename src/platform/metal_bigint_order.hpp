// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ratio>
#include <span>
#include <variant>

namespace glifistore::platform {

inline constexpr std::size_t kMaxMetalBigintOrderRows = 100'000;

struct BigintOrdering {
    bool descending = false;
    bool nulls_first = false;
};

using BigintOrderKey = std::array<std::uint32_t, 4>;

// Transient transfer words in the shader's lane order, followed by a stable tie breaker.
[[nodiscard]] inline std::optional<BigintOrderKey>
encode_bigint_order_key(const Value& value, std::uint32_t ordinal, BigintOrdering ordering) noexcept {
    if (const auto* bigint = std::get_if<std::int64_t>(&value)) {
        auto key = std::bit_cast<std::uint64_t>(*bigint) ^ (std::uint64_t{1} << 63);
        if (ordering.descending) {
            key = ~key;
        }
        return BigintOrderKey{static_cast<std::uint32_t>(ordering.nulls_first),
                              static_cast<std::uint32_t>(key >> 32), static_cast<std::uint32_t>(key),
                              ordinal};
    }
    if (std::holds_alternative<std::monostate>(value)) {
        return BigintOrderKey{static_cast<std::uint32_t>(!ordering.nulls_first), 0, 0, ordinal};
    }
    return std::nullopt;
}

struct MetalBigintOrderTiming {
    std::chrono::nanoseconds pack{};
    std::chrono::nanoseconds submit_and_wait{};
    std::chrono::nanoseconds read_ordinals{};
    std::chrono::duration<double, std::nano> gpu{};
};

enum class MetalBigintOrderPlacement { automatic, gpu_only };

class MetalBigintOrder {
  public:
    /// Transfer the owned sort pipelines and shared key buffer.
    MetalBigintOrder(MetalBigintOrder&&) noexcept;
    MetalBigintOrder& operator=(MetalBigintOrder&&) noexcept;
    /// Release the native sort resources after synchronous work has ended.
    ~MetalBigintOrder();

    /// Open with automatic selection between an ordered input and the GPU sort.
    [[nodiscard]] static Result<MetalBigintOrder> open();
    /// Prepare reusable tile and merge pipelines for the requested placement.
    [[nodiscard]] static Result<MetalBigintOrder> open(MetalBigintOrderPlacement placement);

    // The caller maintains the two disjoint spans throughout the call and serializes use and movement.
    [[nodiscard]] Result<MetalBigintOrderTiming> order(std::span<const Value> values, BigintOrdering ordering,
                                                       std::span<std::uint32_t> ordinals);

  private:
    /// Begin without native resources until the checked factory installs the context.
    MetalBigintOrder() noexcept;
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace glifistore::platform
