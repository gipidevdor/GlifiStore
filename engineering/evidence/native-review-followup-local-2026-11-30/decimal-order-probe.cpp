#include "glifistore/scalars.hpp"

#include <chrono>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using glifistore::Decimal;

Decimal make_decimal(std::int64_t coefficient, std::uint8_t scale) {
  const auto value = Decimal::from_parts(coefficient, scale);
  if (!value) {
    throw std::runtime_error(value.error().message);
  }
  return *value;
}

std::string scaled_digits(const Decimal &value) {
  const auto coefficient = value.coefficient();
  auto digits = std::to_string(coefficient < 0 ? -coefficient : coefficient);
  digits.append(static_cast<std::size_t>(18 - value.scale()), '0');
  digits.insert(0, 36 - digits.size(), '0');
  return digits;
}

std::strong_ordering reference(const Decimal &left, const Decimal &right) {
  const bool left_negative = left.coefficient() < 0;
  const bool right_negative = right.coefficient() < 0;
  if (left_negative != right_negative) {
    return right_negative <=> left_negative;
  }
  const auto order = scaled_digits(left) <=> scaled_digits(right);
  return left_negative ? 0 <=> order : order;
}

std::size_t encode(std::strong_ordering order) {
  return order < 0 ? 1U : (order > 0 ? 3U : 2U);
}

struct Operands {
  Decimal left;
  Decimal right;
};

void compare(std::string_view mode, std::uint64_t seed) {
  constexpr std::size_t kInputs = 8192;
  constexpr std::size_t kPasses = 128;
  std::mt19937_64 bits(seed);
  const auto coefficient = [&] {
    return static_cast<std::int64_t>(bits() % 1999999999999999999ULL) -
           999999999999999999LL;
  };
  std::vector<Operands> operands;
  operands.reserve(kInputs);
  for (std::size_t index = 0; index < kInputs; ++index) {
    if (mode == "ties_and_remainders") {
      const auto coarse =
          static_cast<std::int64_t>(bits() % 2000000001ULL) - 1000000000LL;
      const auto coarse_scale = static_cast<std::uint8_t>(bits() % 11);
      const auto remainder = static_cast<std::int64_t>(bits() % 3) - 1;
      const auto left = make_decimal(coarse, coarse_scale);
      const auto right =
          make_decimal(coarse * 100000000LL + remainder,
                       static_cast<std::uint8_t>(coarse_scale + 8));
      operands.push_back(index % 2 == 0 ? Operands{left, right}
                                        : Operands{right, left});
    } else {
      const auto left_scale = static_cast<std::uint8_t>(bits() % 19);
      const auto right_scale = mode == "same_scale"
                                   ? left_scale
                                   : static_cast<std::uint8_t>(bits() % 19);
      operands.push_back({make_decimal(coefficient(), left_scale),
                          make_decimal(coefficient(), right_scale)});
    }
  }
  std::size_t expected = 0;
  for (const auto &pair : operands) {
    const auto order = reference(pair.left, pair.right);
    if ((pair.left <=> pair.right) != order) {
      throw std::runtime_error(
          "Decimal ordering disagrees with the digit oracle");
    }
    expected += encode(order);
  }
  using Clock = std::chrono::steady_clock;
  const auto started = Clock::now();
  std::size_t digest = 0;
  for (std::size_t pass = 0; pass < kPasses; ++pass) {
    for (const auto &pair : operands) {
      digest += encode(pair.left <=> pair.right);
    }
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                           Clock::now() - started)
                           .count();
  if (digest != expected * kPasses) {
    throw std::runtime_error("timed Decimal digest disagrees with the oracle");
  }
  std::cout << mode << ',' << kInputs * kPasses << ',' << elapsed << ','
            << digest << '\n';
}

} // namespace

int main() {
  try {
    std::cout << "fixture,comparisons,elapsed_ns,digest\n";
    compare("same_scale", 73981);
    compare("mixed_scale", 61231);
    compare("ties_and_remainders", 41091);
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
