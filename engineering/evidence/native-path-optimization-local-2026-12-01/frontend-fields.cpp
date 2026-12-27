#include "glifistore/scalars.hpp"

#include <chrono>
#include <concepts>
#include <cstddef>
#include <iostream>
#include <string_view>

namespace {

template <typename Scalar>
    requires requires(std::string_view text, const Scalar& value) {
        Scalar::parse(text);
        { value == value } -> std::same_as<bool>;
    }
bool measure(std::string_view name, std::string_view text) {
    using Clock = std::chrono::steady_clock;
    const auto expected = Scalar::parse(text);
    if (!expected) {
        return false;
    }
    const auto start = Clock::now();
    for (std::size_t iteration = 0; iteration < 400'000; ++iteration) {
        const auto result = Scalar::parse(text);
        if (!result || *result != *expected) {
            return false;
        }
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
    std::cout << name << ',' << elapsed << '\n';
    return true;
}

} // namespace

int main() {
    return measure<glifistore::Date>("date", "2024-02-29") &&
                   measure<glifistore::Time>("time", "23:59:59.123456") &&
                   measure<glifistore::TimeWithZone>("zoned_time", "23:59:59.123456-12:34") &&
                   measure<glifistore::Timestamp>("timestamp", "1969-12-31T23:59:59.999999Z") &&
                   measure<glifistore::TimestampWithZone>("zoned_timestamp",
                                                          "1970-01-01 05:30:00.000001+05:30")
               ? 0
               : 1;
}
