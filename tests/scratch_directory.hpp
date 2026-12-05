// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "platform/private_scratch.hpp"

#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace glifistore::test {

/// Owns one exclusively created directory for temporary test files.
class ScratchDirectory {
  public:
    /// Reserves a private directory under the configured test root or native temporary directory.
    ScratchDirectory() : path_(acquire()) {}

    /// Removes files under this owner after the fixture's database handles are released.
    ~ScratchDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }

    ScratchDirectory(const ScratchDirectory&) = delete;
    ScratchDirectory& operator=(const ScratchDirectory&) = delete;

    /// Borrows the acquired directory path while this owner is live.
    [[nodiscard]] const std::filesystem::path& path() const& noexcept {
        return path_;
    }

    const std::filesystem::path& path() const&& = delete;

  private:
    /// Creates missing parents, then atomically acquires a private child.
    static std::filesystem::path acquire() {
        const auto* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const auto parent = configured && *configured ? std::filesystem::path(configured)
                                                      : std::filesystem::temp_directory_path();
        std::filesystem::create_directories(parent);
        auto acquired = platform::create_private_scratch(parent);
        if (!acquired) {
            throw std::runtime_error(acquired.error().message);
        }
        return std::move(*acquired);
    }

    const std::filesystem::path path_;
};

} // namespace glifistore::test
