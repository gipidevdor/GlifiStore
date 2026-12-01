#include "execution/named_zone.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using glifistore::Result;
using glifistore::Timestamp;
using glifistore::detail::NamedZone;

template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

struct Fixture {
    std::string_view zone;
    std::string_view civil;
    std::int64_t offset_seconds;
};

void measure(Fixture fixture) {
    constexpr std::size_t sample_count = 250'000;
    const auto zone = take(NamedZone::load(fixture.zone));
    const auto seed = take(Timestamp::parse(fixture.civil)).microseconds_since_epoch();
    std::vector<Timestamp> values;
    for (std::int64_t index = 0; index < 251; ++index) {
        const auto civil = take(Timestamp::from_microseconds(seed + index * 12'501));
        const auto utc = take(zone.to_instant(civil));
        if (utc.coordinate() != civil.microseconds_since_epoch() - fixture.offset_seconds * 1'000'000 ||
            take(zone.to_civil(utc)) != civil) {
            throw std::runtime_error("named-zone conversion differs from the checked fixture");
        }
        values.push_back(civil);
    }
    std::uint64_t digest = 0;
    const auto start = Clock::now();
    for (std::size_t index = 0; index < sample_count; ++index) {
        const auto utc = take(zone.to_instant(values[index % values.size()]));
        digest += static_cast<std::uint64_t>(utc.coordinate());
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
    std::cout << fixture.zone << ',' << zone.offset_candidate_count() << ',' << sample_count << ','
              << elapsed.count() << ',' << digest << '\n';
}

} // namespace

int main() try {
    const auto rome = take(NamedZone::load("Europe/Rome"));
    if (rome.to_instant(take(Timestamp::parse("2025-03-30 02:30:00.001"))) ||
        rome.to_instant(take(Timestamp::parse("2025-10-26 02:30:00.001")))) {
        throw std::runtime_error("named-zone gap or overlap must reject");
    }
    for (const auto fixture : std::array{Fixture{"UTC", "1969-12-31 23:59:59.000001", 0},
                                         Fixture{"Africa/Monrovia", "1969-12-31 23:59:59.000001", -2670},
                                         Fixture{"Europe/Rome", "2025-01-15 12:00:00.000001", 3600}}) {
        measure(fixture);
    }
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
