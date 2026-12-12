// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cstddef>

namespace glifistore::platform {

inline constexpr std::size_t kMaximumDispatchItems = 1'000'000;
inline constexpr std::size_t kMaximumDispatchWorkers = 16;

// Private measurement adapter. Context and callable are borrowed until return.
// Success invokes each index once; callbacks must synchronize shared state.
// The caller completes index zero before Dispatch runs the remaining work.
// At most worker_limit callbacks overlap within this invocation; independent
// invocations do not share a process-wide admission gate or worker budget.
// Callback failures cancel further claims; started work quiesces before return.
[[nodiscard]] Result<void> dispatch_batch(std::size_t count, std::size_t worker_limit, const void* context,
                                          void (*invoke)(const void*, std::size_t));

} // namespace glifistore::platform
