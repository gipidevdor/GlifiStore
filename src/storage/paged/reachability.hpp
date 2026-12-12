// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <functional>

namespace glifistore::storage::paged {

using ReachablePageReader = std::function<Result<void>(PageRef, PageKind, std::span<std::byte>)>;

/// Visit each catalog content edge through the supplied checked reader. The catalog scan admits
/// structural ownership and reachability. It does not expose rows or publish a catalog.
[[nodiscard]] Result<void> walk_reachable_content(const Anchor& anchor, const RootSet& roots,
                                                  const ReachablePageReader& read);

} // namespace glifistore::storage::paged
