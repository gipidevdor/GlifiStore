// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/file.hpp"

#include <cstdlib>

namespace glifistore::storage::paged {

Result<std::unique_ptr<File>> File::open_or_create(const std::filesystem::path& path) {
    return open_or_create_with_limits(path, {});
}

Result<std::unique_ptr<File>> File::open_or_create_with_limits(const std::filesystem::path& path,
                                                               Limits limits) {
    Identity identity;
    ::arc4random_buf(&identity.low, sizeof(identity.low));
    ::arc4random_buf(&identity.high, sizeof(identity.high));
    if (identity == Identity{}) {
        identity.low = 1;
    }
    return open_or_create(path, identity, limits);
}

} // namespace glifistore::storage::paged
