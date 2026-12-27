// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/named_zone.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace glifistore::detail {
namespace {

constexpr std::int64_t kMicrosecondsPerSecond = 1'000'000;
constexpr std::int32_t kMinOffsetSeconds = -89'999;
constexpr std::int32_t kMaxOffsetSeconds = 93'599;
constexpr std::size_t kMaxTzifBytes = 1024 * 1024;
constexpr std::size_t kHeaderBytes = 44;
constexpr std::size_t kLocalTimeTypeBytes = 6;

struct CoreFoundationRelease {
    /// Release the retained Core Foundation reference when its unique owner ends.
    void operator()(CFTypeRef ref) const noexcept {
        CFRelease(ref);
    }
};

template <std::convertible_to<CFTypeRef> Ref>
using CFHandle = std::unique_ptr<std::remove_pointer_t<Ref>, CoreFoundationRelease>;

/// Admit UTC or bounded ASCII region identifiers with nonempty path components.
bool valid_name(std::string_view name) noexcept {
    if (name == "UTC") {
        return true;
    }
    return name.size() <= 255 && name.contains('/') && !name.starts_with('/') && !name.ends_with('/') &&
           !name.contains("//") && std::ranges::all_of(name, [](char byte) {
               return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
                      (byte >= '0' && byte <= '9') || byte == '/' || byte == '_' || byte == '+' ||
                      byte == '-';
           });
}

/// Restrict native offsets to the signed seconds domain admitted by the converter.
bool valid_offset(std::int32_t seconds) noexcept {
    return seconds >= kMinOffsetSeconds && seconds <= kMaxOffsetSeconds;
}

/// Report unsupported or malformed rules through the shared native diagnostic.
Error bad_zone_rules() {
    return {ErrorCode::unsupported, "unsupported native time zone rules"};
}

// TZif is the external big-endian rule source. Database values retain their own LE codec.
std::uint32_t read_be32(std::string_view four_bytes) noexcept {
    std::uint32_t value = 0;
    for (const char byte : four_bytes) {
        value = (value << 8) | static_cast<unsigned char>(byte);
    }
    return value;
}

struct TzifBlock {
    std::string_view types;
    std::string_view tail;
};

/// Check header counts and byte extent before borrowing the type records and tail.
[[nodiscard]] Result<TzifBlock> tzif_block(std::string_view bytes, std::size_t time_width) {
    if (bytes.size() < kHeaderBytes || !bytes.starts_with("TZif")) {
        return std::unexpected(bad_zone_rules());
    }
    const auto utc = read_be32(bytes.substr(20, 4));
    const auto standard = read_be32(bytes.substr(24, 4));
    const auto leaps = read_be32(bytes.substr(28, 4));
    const auto transitions = read_be32(bytes.substr(32, 4));
    const auto types = read_be32(bytes.substr(36, 4));
    const auto names = read_be32(bytes.substr(40, 4));
    if (types == 0 || types > 256 || names == 0 || names > kMaxTzifBytes || leaps != 0 ||
        transitions > kMaxTzifBytes || (utc != 0 && utc != types) || (standard != 0 && standard != types)) {
        return std::unexpected(bad_zone_rules());
    }
    // Both variable counts are <= 1 MiB. The block extent fits size_t even before admission.
    const auto type_start = kHeaderBytes + transitions * (time_width + 1);
    const auto type_bytes = types * kLocalTimeTypeBytes;
    const auto end = type_start + type_bytes + names + standard + utc;
    if (end > bytes.size()) {
        return std::unexpected(bad_zone_rules());
    }
    return TzifBlock{bytes.substr(type_start, type_bytes), bytes.substr(end)};
}

/// Recognize the ASCII letters used by unquoted zone abbreviations.
bool ascii_alpha(char byte) noexcept {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
}

/// Recognize decimal digits without consulting locale.
bool ascii_digit(char byte) noexcept {
    return byte >= '0' && byte <= '9';
}

/// Consume an admitted bracketed or bare designation from the rule prefix.
bool take_designation(std::string_view& text) noexcept {
    if (text.starts_with('<')) {
        const auto end = text.find('>');
        if (end == std::string_view::npos || end <= 3 ||
            !std::ranges::all_of(text.substr(1, end - 1), [](char byte) {
                return ascii_alpha(byte) || ascii_digit(byte) || byte == '+' || byte == '-';
            })) {
            return false;
        }
        text.remove_prefix(end + 1);
        return true;
    }
    const auto end = std::ranges::find_if_not(text, ascii_alpha);
    const auto size = static_cast<std::size_t>(end - text.begin());
    text.remove_prefix(size);
    return size >= 3;
}

/// Read one or two offset digits and leave the remaining rule borrowed.
std::optional<std::int32_t> take_field(std::string_view& text) noexcept {
    if (text.empty() || !ascii_digit(text.front())) {
        return std::nullopt;
    }
    auto value = static_cast<std::int32_t>(text.front() - '0');
    text.remove_prefix(1);
    if (!text.empty() && ascii_digit(text.front())) {
        value = value * 10 + static_cast<std::int32_t>(text.front() - '0');
        text.remove_prefix(1);
    }
    return value;
}

/// Parse bounded clock fields and reverse the POSIX offset sign.
std::optional<std::int32_t> take_offset(std::string_view& text) noexcept {
    // POSIX TZ signs describe the adjustment from local time to UTC.
    const bool positive = text.starts_with('-');
    if (positive || text.starts_with('+')) {
        text.remove_prefix(1);
    }
    const auto hours = take_field(text);
    if (!hours) {
        return std::nullopt;
    }
    auto seconds = *hours * 3600;
    for (const auto multiplier : {60, 1}) {
        if (!text.starts_with(':')) {
            break;
        }
        text.remove_prefix(1);
        const auto field = take_field(text);
        if (!field || *field >= 60) {
            return std::nullopt;
        }
        seconds += *field * multiplier;
    }
    return positive ? seconds : -seconds;
}

/// Extract standard and daylight offsets from the footer and leave recurrence to Core Foundation.
[[nodiscard]] Result<void> append_footer_offsets(std::string_view footer,
                                                 std::vector<std::int32_t>& offsets) {
    if (footer.size() < 2 || !footer.starts_with('\n') || !footer.ends_with('\n')) {
        return std::unexpected(bad_zone_rules());
    }
    footer.remove_prefix(1);
    footer.remove_suffix(1);
    if (footer.empty()) {
        return {};
    }
    if (footer.contains('\n') || !take_designation(footer)) {
        return std::unexpected(bad_zone_rules());
    }
    const auto standard = take_offset(footer);
    if (!standard || !valid_offset(*standard)) {
        return std::unexpected(bad_zone_rules());
    }
    offsets.push_back(*standard);
    if (footer.empty()) {
        return {};
    }
    if (!take_designation(footer)) {
        return std::unexpected(bad_zone_rules());
    }
    const auto daylight =
        footer.empty() || footer.starts_with(',') ? std::optional{*standard + 3600} : take_offset(footer);
    if (!daylight || !valid_offset(*daylight) || (!footer.empty() && !footer.starts_with(','))) {
        return std::unexpected(bad_zone_rules());
    }
    // Core Foundation evaluates the remaining recurrence rule.
    offsets.push_back(*daylight);
    return {};
}

/// Collect admitted offsets from the selected TZif block and footer, then sort and deduplicate.
[[nodiscard]] Result<std::vector<std::int32_t>> possible_offsets(CFTimeZoneRef zone) {
    const auto data = CFTimeZoneGetData(zone);
    if (!data) {
        return std::unexpected(bad_zone_rules());
    }
    const auto length = CFDataGetLength(data);
    if (length < static_cast<CFIndex>(kHeaderBytes) || length > static_cast<CFIndex>(kMaxTzifBytes)) {
        return std::unexpected(bad_zone_rules());
    }
    const auto* raw = CFDataGetBytePtr(data);
    if (!raw) {
        return std::unexpected(bad_zone_rules());
    }
    const std::string_view bytes{reinterpret_cast<const char*>(raw), static_cast<std::size_t>(length)};
    auto block = tzif_block(bytes, 4);
    if (!block) {
        return std::unexpected(block.error());
    }
    const auto version = bytes[4];
    if (version != '\0') {
        if ((version != '2' && version != '3' && version != '4') || block->tail.size() < kHeaderBytes ||
            block->tail[4] != version) {
            return std::unexpected(bad_zone_rules());
        }
        block = tzif_block(block->tail, 8);
        if (!block) {
            return std::unexpected(block.error());
        }
    } else if (!block->tail.empty()) {
        return std::unexpected(bad_zone_rules());
    }
    std::vector<std::int32_t> offsets;
    offsets.reserve(block->types.size() / kLocalTimeTypeBytes + 2);
    for (std::size_t position = 0; position < block->types.size(); position += kLocalTimeTypeBytes) {
        const auto seconds = std::bit_cast<std::int32_t>(read_be32(block->types.substr(position, 4)));
        if (!valid_offset(seconds)) {
            return std::unexpected(bad_zone_rules());
        }
        offsets.push_back(seconds);
    }
    if (version != '\0') {
        const auto footer = append_footer_offsets(block->tail, offsets);
        if (!footer) {
            return std::unexpected(footer.error());
        }
    }
    std::ranges::sort(offsets);
    offsets.erase(std::ranges::unique(offsets).begin(), offsets.end());
    return offsets;
}

/// Floor negative epoch microseconds to their containing whole second.
std::int64_t floor_seconds(std::int64_t microseconds) noexcept {
    return std::chrono::floor<std::chrono::seconds>(std::chrono::microseconds(microseconds)).count();
}

/// Validate the native offset and verify it occurs in the admitted candidate set.
[[nodiscard]] Result<std::int32_t> native_offset(CFTimeZoneRef zone, std::span<const std::int32_t> offsets,
                                                 std::int64_t utc_seconds) {
    // The full Gregorian timestamp range plus any admitted offset has fewer than 2^53 seconds.
    const auto native_time = static_cast<double>(utc_seconds) - kCFAbsoluteTimeIntervalSince1970;
    const auto raw = CFTimeZoneGetSecondsFromGMT(zone, native_time);
    if (!std::isfinite(raw) || raw < kMinOffsetSeconds || raw > kMaxOffsetSeconds || std::trunc(raw) != raw) {
        return std::unexpected(bad_zone_rules());
    }
    const auto offset = static_cast<std::int32_t>(raw);
    if (!std::ranges::binary_search(offsets, offset)) {
        return std::unexpected(bad_zone_rules());
    }
    return offset;
}

} // namespace

struct NamedZone::State {
    CFHandle<CFTimeZoneRef> zone;
    std::vector<std::int32_t> offsets;
};

/// Own the checked native zone and its sorted offsets as immutable state.
NamedZone::NamedZone(std::unique_ptr<const State> state) noexcept : state_(std::move(state)) {}

NamedZone::NamedZone(NamedZone&&) noexcept = default;
NamedZone& NamedZone::operator=(NamedZone&&) noexcept = default;
NamedZone::~NamedZone() = default;

/// Admit the name, resolve the native zone and derive its checked offsets.
[[nodiscard]] Result<NamedZone> NamedZone::load(std::string_view name) {
    if (!valid_name(name)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "invalid named time zone"});
    }
    const CFHandle<CFStringRef> id(
        CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(name.data()),
                                static_cast<CFIndex>(name.size()), kCFStringEncodingASCII, false));
    if (!id) {
        return std::unexpected(Error{ErrorCode::limit, "could not allocate time zone name"});
    }
    CFHandle<CFTimeZoneRef> zone(CFTimeZoneCreateWithName(kCFAllocatorDefault, id.get(), false));
    if (!zone) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "unknown named time zone"});
    }
    auto offsets = possible_offsets(zone.get());
    if (!offsets) {
        return std::unexpected(offsets.error());
    }
    return NamedZone(std::make_unique<const State>(State{std::move(zone), std::move(*offsets)}));
}

/// Expose the candidate count used to charge civil-time inversion.
std::size_t NamedZone::offset_candidate_count() const noexcept {
    return state_->offsets.size();
}

/// Round-trip each admitted offset and require exactly one matching UTC instant.
[[nodiscard]] Result<TimestampWithZone> NamedZone::to_instant(const Timestamp& civil) const {
    const auto microseconds = civil.microseconds_since_epoch();
    const auto seconds = floor_seconds(microseconds);
    std::optional<std::int32_t> match;
    for (const auto offset : state_->offsets) {
        const auto observed = native_offset(state_->zone.get(), state_->offsets, seconds - offset);
        if (!observed) {
            return std::unexpected(observed.error());
        }
        if (*observed != offset) {
            continue;
        }
        if (match) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "ambiguous local timestamp in named zone"});
        }
        match = offset;
    }
    if (!match) {
        return std::unexpected(
            Error{ErrorCode::invalid_argument, "nonexistent local timestamp in named zone"});
    }
    return TimestampWithZone::from_coordinate(microseconds - std::int64_t{*match} * kMicrosecondsPerSecond);
}

/// Resolve the native offset at the instant and recheck the resulting civil coordinate.
[[nodiscard]] Result<Timestamp> NamedZone::to_civil(const TimestampWithZone& instant) const {
    const auto offset =
        native_offset(state_->zone.get(), state_->offsets, floor_seconds(instant.coordinate()));
    if (!offset) {
        return std::unexpected(offset.error());
    }
    return Timestamp::from_microseconds(instant.coordinate() +
                                        std::int64_t{*offset} * kMicrosecondsPerSecond);
}

} // namespace glifistore::detail
