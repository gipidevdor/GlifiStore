// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "platform/darwin_file.hpp"

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <unistd.h>
#include <utility>

namespace glifistore::platform {

/// Atomically create an owned directory accessible only to the current user.
[[nodiscard]] inline Result<std::filesystem::path>
create_private_scratch(const std::filesystem::path& parent) {
    if (auto admitted = detail::admit_native_path(parent); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    auto pattern = (parent / "glifistore-import-XXXXXX").native();
    if (::mkdtemp(pattern.data()) == nullptr) {
        return std::unexpected(detail::io_error("create private import directory", errno));
    }
    try {
        return std::filesystem::path{pattern};
    } catch (...) {
        static_cast<void>(::rmdir(pattern.c_str()));
        throw;
    }
}

} // namespace glifistore::platform
