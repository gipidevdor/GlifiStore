// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

enum class Cut { none, end_of_file, io };

struct Request {
    std::uint64_t offset{};
    std::size_t count{};
};

struct Trace {
    std::array<Request, 8> reads{};
    std::size_t read_count{};
    std::size_t stat_count{};
};

void start_trace(Cut cut) noexcept;
Trace finish_trace() noexcept;
