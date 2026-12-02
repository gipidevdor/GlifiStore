// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/ordered_sort_work.hpp"

#include "platform/target.hpp"

#include <Availability.h>
#include <version>

namespace glifistore::platform {

// Exact for an increasing Row range with a single BIGINT comparator on the
// qualified libc++ implementation. Other toolchains perform the ordinary sort.
std::optional<std::size_t> ascending_row_sort_work(std::uint32_t count) noexcept {
#if defined(__aarch64__) && __apple_build_version__ == 21000401 && _LIBCPP_VERSION == 220106
#if !defined(_LIBCPP_DEBUG_RANDOMIZE_UNSPECIFIED_STABILITY)
    if constexpr (__MAC_OS_X_VERSION_MAX_ALLOWED == 270200 &&
                  _LIBCPP_HARDENING_MODE != _LIBCPP_HARDENING_MODE_DEBUG) {
        if (count < 24) {
            return count == 0 ? 0 : count - 1;
        }
        // Pivot selection, one complete partition and two successful insertion checks.
        return 2 * static_cast<std::size_t>(count) + (count > 128 ? 6 : 1);
    }
#endif
#endif
    static_cast<void>(count);
    return std::nullopt;
}

} // namespace glifistore::platform
