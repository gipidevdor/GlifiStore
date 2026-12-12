// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <chrono>
#include <filesystem>
#include <fstream>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace glifistore::tooling {

/// Own an exclusively created directory and clean it up on every ordinary exit.
class ScratchDirectory {
  public:
    explicit ScratchDirectory(const std::filesystem::path& parent) {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        for (unsigned attempt = 0; attempt < 32; ++attempt) {
            path_ = parent / (".glifistore-staging-" + std::to_string(stamp) + "-" + std::to_string(attempt));
            if (std::filesystem::create_directory(path_)) {
                return;
            }
        }
        throw std::runtime_error("cannot acquire output staging directory");
    }

    ~ScratchDirectory() noexcept {
        try {
            std::error_code ignored;
            std::filesystem::remove_all(path_, ignored);
        } catch (const std::bad_alloc&) {
            // Cleanup cannot replace an outcome already selected during publication.
        }
    }

    ScratchDirectory(const ScratchDirectory&) = delete;
    ScratchDirectory& operator=(const ScratchDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const& noexcept {
        return path_;
    }

    const std::filesystem::path& path() const&& = delete;

  private:
    std::filesystem::path path_;
};

/// Write and close a file that the caller already owns privately.
inline void write_file(const std::filesystem::path& path, std::string_view contents) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << contents;
    output.close();
    if (!output) {
        throw std::runtime_error("cannot write file: " + path.string());
    }
}

/// Replace a literal output entry only after a same-directory staged write succeeds.
inline void publish_file(const std::filesystem::path& destination, std::string_view contents,
                         std::string_view invalid_destination) {
    std::error_code error;
    const auto entry = std::filesystem::symlink_status(destination, error);
    if (entry.type() != std::filesystem::file_type::not_found &&
        (error || !std::filesystem::is_regular_file(entry))) {
        throw std::runtime_error(std::string(invalid_destination));
    }
    const ScratchDirectory stage(destination.has_parent_path() ? destination.parent_path() : ".");
    const auto file = stage.path() / "output";
    write_file(file, contents);
    std::filesystem::rename(file, destination);
}

} // namespace glifistore::tooling
