#pragma once

#include <cstddef>
#include <string_view>

namespace glifistore::platform {

inline constexpr std::size_t kSqlSpaceVectorBytes = 16;

// Return the length of the leading run of the six ASCII whitespace bytes.
[[nodiscard]] std::size_t sql_ascii_space_prefix(std::string_view input) noexcept;

} // namespace glifistore::platform
