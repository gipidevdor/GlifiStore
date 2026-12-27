// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/ordered_sort_work.hpp"

#include "platform/target.hpp"

#include <Availability.h>
#include <version>

namespace glifistore::platform {

/// Gate comparison counts on the reviewed architecture, compiler, SDK and libc++ configuration.
bool has_qualified_comparison_work() noexcept {
#if defined(__aarch64__) && defined(__apple_build_version__) && _LIBCPP_VERSION == 220106
#if !defined(_LIBCPP_DEBUG_RANDOMIZE_UNSPECIFIED_STABILITY)
    constexpr auto sdk = __MAC_OS_X_VERSION_MAX_ALLOWED;
    constexpr auto compiler = __apple_build_version__;
    constexpr bool reviewed =
        (compiler == 21000401 && (sdk == 270200 || sdk == 270300)) || (compiler == 21000503 && sdk == 270300);
    return reviewed && _LIBCPP_HARDENING_MODE != _LIBCPP_HARDENING_MODE_DEBUG;
#endif
#endif
    return false;
}

/// Compute the qualified ascending-sort comparison count for the admitted row extent.
std::optional<std::size_t> ascending_row_sort_work(std::uint32_t count) noexcept {
    if (!has_qualified_comparison_work()) {
        return std::nullopt;
    }
    if (count < 24) {
        return count == 0 ? 0 : count - 1;
    }
    // Pivot selection, one complete partition and two successful insertion checks.
    return 2 * static_cast<std::size_t>(count) + (count > 128 ? 6 : 1);
}

} // namespace glifistore::platform
