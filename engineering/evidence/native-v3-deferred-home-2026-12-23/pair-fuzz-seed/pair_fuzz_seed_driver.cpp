// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause
#include <array>
#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t*, std::size_t);

int main() {
    constexpr std::array<std::uint8_t, 4> controls{0, 32, 33, 51};
    for (auto control : controls) {
        if (LLVMFuzzerTestOneInput(&control, 1) != 0) {
            return 1;
        }
    }
    return 0;
}
