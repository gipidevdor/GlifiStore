// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "reference_measurement.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using glifistore::ErrorCode;
using glifistore::bench::BenchmarkProcessMetrics;
using glifistore::bench::write_process_metrics;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

void rejected(const BenchmarkProcessMetrics& before, const BenchmarkProcessMetrics& after,
              std::int64_t wall_ns, ErrorCode diagnostic = ErrorCode::io) {
    std::ostringstream stream;
    const auto result = write_process_metrics(stream, before, after, wall_ns);
    require(!result && result.error().code == diagnostic, "invalid telemetry interval was admitted");
    require(stream.view().empty(), "rejected telemetry polluted output");
}

/// Check counter regression independently of kernel scheduling and measurement noise.
void intervals() {
    constexpr std::int64_t kWallNs = 1'000;
    BenchmarkProcessMetrics before{};
    before.process = 1;
    before.start_abstime = 2;
    auto after = before;
    rejected(before, after, 0);
    rejected(before, after, -1);
    after.process = 2;
    rejected(before, after, kWallNs);
    after = before;
    after.start_abstime = 3;
    rejected(before, after, kWallNs);
    after = before;
    constexpr std::array counters{
        &BenchmarkProcessMetrics::cpu_user_ns,     &BenchmarkProcessMetrics::cpu_system_ns,
        &BenchmarkProcessMetrics::disk_read_bytes, &BenchmarkProcessMetrics::disk_write_bytes,
        &BenchmarkProcessMetrics::block_input_ops, &BenchmarkProcessMetrics::block_output_ops,
        &BenchmarkProcessMetrics::pageins,         &BenchmarkProcessMetrics::context_switches};
    for (const auto counter : counters) {
        before.*counter = 1;
        rejected(before, after, kWallNs);
        before.*counter = 0;
    }
    before.memory.peak_bytes = 1;
    rejected(before, after, kWallNs);
    before.memory.peak_bytes = 0;
    before.page_faults = 2;
    after.page_faults = 1;
    rejected(before, after, kWallNs);
    after.page_faults.reset();
    before.page_faults.reset();
    before.energy_nj = 2;
    after.energy_nj = 1;
    rejected(before, after, kWallNs);
    before.energy_nj.reset();
    after.energy_nj.reset();
    after.cpu_user_ns = std::numeric_limits<std::uint64_t>::max();
    after.cpu_system_ns = 1;
    rejected(before, after, kWallNs, ErrorCode::limit);
    after = before;
    after.block_input_ops = std::numeric_limits<std::uint64_t>::max();
    after.block_output_ops = 1;
    rejected(before, after, kWallNs, ErrorCode::limit);
}

/// Force stream settings that would produce invalid decimal JSON if inherited.
class CommaDecimal : public std::numpunct<char> {
  public:
    CommaDecimal() : std::numpunct<char>(1) {}

  private:
    char do_decimal_point() const override {
        return ',';
    }
};

void emit_metrics() {
    BenchmarkProcessMetrics before{};
    before.process = 1;
    before.cpu_user_ns = 10;
    before.cpu_system_ns = 20;
    before.disk_read_bytes = 300;
    before.energy_nj = 100;
    auto after = before;
    after.cpu_user_ns = 210;
    after.cpu_system_ns = 320;
    after.disk_read_bytes = 350;
    after.energy_nj = 101;
    after.block_input_ops = 2;
    after.block_output_ops = 3;
    after.pageins = 7;
    after.context_switches = 4;
    after.memory = {2'048, 4'096};
    // The positive reference count instructs the locale to borrow the facet.
    // It lives until after the stream and its locale have been destroyed.
    CommaDecimal decimal;
    std::ostringstream stream;
    stream.imbue(std::locale(std::locale::classic(), &decimal));
    stream.setf(std::ios_base::hex, std::ios_base::basefield);
    stream.setf(std::ios_base::showpos);
    const auto flags = stream.flags();
    require(write_process_metrics(stream, before, after, 1'000).has_value(), "valid telemetry rejected");
    const auto emitted = stream.view();
    require(emitted.contains("\"cpu_total_ns\":500") && emitted.contains("\"cpu_utilization_percent\":50") &&
                emitted.contains("\"disk_read_bytes\":50") && emitted.contains("\"block_input_ops\":2") &&
                emitted.contains("\"block_output_ops\":3") && emitted.contains("\"page_faults\":null") &&
                emitted.contains("\"pageins\":7") && emitted.contains("\"context_switches\":4") &&
                emitted.contains("\"energy_nj\":1") && emitted.contains("\"average_power_watts\":0.001") &&
                emitted.contains("\"current_rss_bytes\":2048") && emitted.contains("\"peak_rss_bytes\":4096"),
            "telemetry fields differ from oracle");
    require(stream.flags() == flags, "telemetry altered output flags");
    before.energy_nj = 0;
    after.energy_nj = 0;
    std::ostringstream no_energy;
    require(write_process_metrics(no_energy, before, after, 1'000).has_value() &&
                no_energy.view().contains("\"energy_nj\":null") &&
                no_energy.view().contains("\"average_power_watts\":null"),
            "all-zero energy was treated as available");
    before.energy_nj.reset();
    after.energy_nj = 10;
    std::ostringstream missing_endpoint;
    require(write_process_metrics(missing_endpoint, before, after, 1'000).has_value() &&
                missing_endpoint.view().contains("\"energy_nj\":null"),
            "missing energy endpoint was treated as available");
    std::ostringstream failed;
    failed.setstate(std::ios_base::badbit);
    const auto error = write_process_metrics(failed, before, after, 1'000);
    require(!error && error.error().code == ErrorCode::io, "output failure was not propagated");
}

void timeval_bounds() {
    using glifistore::platform::detail::benchmark_timeval_ns;
    require(benchmark_timeval_ns({1, 999'999}) == 1'999'999'000, "timeval conversion mismatch");
    require(!benchmark_timeval_ns({-1, 0}), "negative seconds were admitted");
    require(!benchmark_timeval_ns({0, -1}), "negative micros were admitted");
    require(!benchmark_timeval_ns({0, 1'000'000}), "out-of-range micros were admitted");
    const timeval too_large{std::numeric_limits<decltype(timeval{}.tv_sec)>::max(), 0};
    require(!benchmark_timeval_ns(too_large), "timeval overflow was admitted");
}

void native_capture() {
    using Clock = std::chrono::steady_clock;
    const auto started = Clock::now();
    const auto before = glifistore::bench::capture_metrics();
    const auto after = glifistore::bench::capture_metrics();
    const auto wall = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started).count();
    require(before.has_value() && after.has_value(), "native telemetry capture failed");
    require(after->process > 0 && after->memory.current_bytes > 0 && after->memory.peak_bytes > 0,
            "invalid native process identity or RSS");
    std::ostringstream stream;
    require(write_process_metrics(stream, *before, *after, wall).has_value(),
            "native telemetry interval failed");
}

} // namespace

int main() try {
    timeval_bounds();
    intervals();
    emit_metrics();
    native_capture();
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
