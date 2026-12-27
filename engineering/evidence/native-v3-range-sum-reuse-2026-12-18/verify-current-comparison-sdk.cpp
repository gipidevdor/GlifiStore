// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/ordered_sort_work.hpp"

#include <Availability.h>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <version>

#if !defined(__aarch64__) || defined(_LIBCPP_DEBUG_RANDOMIZE_UNSPECIFIED_STABILITY)
#error Unsupported comparison configuration
#endif

static_assert(__apple_build_version__ == 21000503);
static_assert(__MAC_OS_X_VERSION_MAX_ALLOWED == 270300);
static_assert(_LIBCPP_VERSION == 220106);
static_assert(_LIBCPP_HARDENING_MODE != _LIBCPP_HARDENING_MODE_DEBUG);

int main() {
    constexpr std::array<std::uint32_t, 4> counts{23, 24, 128, 129};
    constexpr std::array<std::size_t, 4> charges{22, 49, 257, 264};
    if (!glifistore::platform::has_qualified_comparison_work()) {
        return EXIT_FAILURE;
    }
    for (std::size_t index = 0; index < counts.size(); ++index) {
        if (glifistore::platform::ascending_row_sort_work(counts[index]) != charges[index]) {
            return EXIT_FAILURE;
        }
    }
    std::println("Qualified SDK {} with Apple Clang build {} and libc++ {}", __MAC_OS_X_VERSION_MAX_ALLOWED,
                 __apple_build_version__, _LIBCPP_VERSION);
}
