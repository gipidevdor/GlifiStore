#include "glifistore/scalars.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

struct DecimalCase {
  std::string_view input;
  std::int64_t coefficient;
  std::uint8_t scale;
};

template <typename Check> void measure(std::string_view mode, Check check) {
  constexpr std::size_t kCalls = 131072;
  for (std::size_t warmup = 0; warmup < 64; ++warmup) {
    check(warmup);
  }
  const auto start = std::chrono::steady_clock::now();
  for (std::size_t index = 0; index < kCalls; ++index) {
    check(index);
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now() - start);
  std::cout << mode << ',' << kCalls << ',' << elapsed.count() << '\n';
}

template <std::size_t Count>
void parsed(std::string_view mode,
            const std::array<DecimalCase, Count> &cases) {
  measure(mode, [&](std::size_t index) {
    const auto &expected = cases[index % cases.size()];
    const auto observed = glifistore::Decimal::parse(expected.input);
    if (!observed || observed->coefficient() != expected.coefficient ||
        observed->scale() != expected.scale) {
      throw std::runtime_error(
          "decimal parse differs from exact coefficient and scale");
    }
  });
}

} // namespace

int main() {
  try {
    constexpr std::array short_values{
        DecimalCase{"1.20", 120, 2}, DecimalCase{"0", 0, 0},
        DecimalCase{"-0.01", -1, 2}, DecimalCase{"+13", 13, 0}};
    constexpr std::array long_values{
        DecimalCase{"999999999999999999", 999999999999999999, 0},
        DecimalCase{"-1234567890123456.78", -123456789012345678, 2},
        DecimalCase{"0.000000000000000001", 1, 18},
        DecimalCase{"99999999999999999.0", 999999999999999990, 1}};
    constexpr std::array overflowing{
        "9999999999999999990", "-1000000000000000000", "0.0000000000000000001",
        "999999999999999999.0"};
    std::cout << "mode,calls,elapsed_ns\n";
    parsed("short", short_values);
    parsed("long", long_values);
    measure("overflow", [&](std::size_t index) {
      const auto outcome =
          glifistore::Decimal::parse(overflowing[index % overflowing.size()]);
      if (outcome || outcome.error().code != glifistore::ErrorCode::limit) {
        throw std::runtime_error("overflow fixture did not produce limit");
      }
    });
  } catch (const std::exception &failure) {
    std::cerr << failure.what() << '\n';
    return 1;
  }
}
