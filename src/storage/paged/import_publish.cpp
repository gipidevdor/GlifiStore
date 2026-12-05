// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "storage/paged/import_publish.hpp"

#include "vfs/native_file.hpp"

#include <cstddef>
#include <exception>
#include <new>
#include <string>
#include <system_error>
#include <utility>

namespace glifistore::storage::paged {
namespace {

using vfs::detail::NativeFile;

/// Require a filename and reject embedded native NUL bytes.
bool valid_name(const std::filesystem::path& path) {
    return path.has_filename() && path.native().find(std::filesystem::path::value_type{}) ==
                                      std::filesystem::path::string_type::npos;
}

/// Resolve paths without a parent component relative to the working directory.
std::filesystem::path parent(const std::filesystem::path& path) {
    return path.has_parent_path() ? path.parent_path() : std::filesystem::path{"."};
}

/// Append the sidecar suffix to the staged main-file name.
std::filesystem::path wal_name(std::filesystem::path main) {
    main += ".wal";
    return main;
}

/// Require a private staging directory directly beneath the destination directory.
bool private_stage_directory(const std::filesystem::path& staged_main,
                             const std::filesystem::path& destination) {
    const auto stage_parent = std::filesystem::canonical(parent(staged_main));
    const auto destination_parent = std::filesystem::canonical(parent(destination));
    const auto stage_status = std::filesystem::status(stage_parent);
    using Perms = std::filesystem::perms;
    return std::filesystem::is_directory(stage_status) &&
           (stage_status.permissions() & (Perms::group_all | Perms::others_all)) == Perms::none &&
           !std::filesystem::equivalent(stage_parent, destination_parent) &&
           std::filesystem::equivalent(stage_parent.parent_path(), destination_parent);
}

/// Inspect the entry without following symbolic links and preserve absence as a result.
[[nodiscard]] Result<std::filesystem::file_status> entry_status(const std::filesystem::path& path) {
    std::error_code failure;
    const auto status = std::filesystem::symlink_status(path, failure);
    if (failure && status.type() != std::filesystem::file_type::not_found) {
        return std::unexpected(Error{ErrorCode::io, "inspect paged import entry: " + failure.message()});
    }
    return status;
}

/// Lock an existing regular staged file and reject aliased names.
[[nodiscard]] Result<bool> open_private_stage_file(const std::filesystem::path& path, NativeFile& file) {
    auto status = entry_status(path);
    if (!status) {
        return std::unexpected(std::move(status.error()));
    }
    if (!std::filesystem::exists(*status)) {
        return false;
    }
    if (!std::filesystem::is_regular_file(*status)) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "paged stage requires regular files"});
    }
    auto opened = file.open_existing(path);
    if (!opened) {
        return std::unexpected(std::move(opened.error()));
    }
    if (!*opened) {
        return std::unexpected(Error{ErrorCode::conflict, "paged staged file disappeared"});
    }
    if (auto locked = file.lock(); !locked) {
        return std::unexpected(std::move(locked.error()));
    }
    if (std::filesystem::hard_link_count(path) != 1) {
        return std::unexpected(Error{ErrorCode::conflict, "paged staged file has another link"});
    }
    return true;
}

/// Match the physical size and both root slots against the verified anchor.
[[nodiscard]] Result<void> check_stage_extent_and_anchors(const NativeFile& main, const Anchor& expected) {
    auto target_extent = main_extent(expected.high_water);
    if (!target_extent) {
        return std::unexpected(std::move(target_extent.error()));
    }
    auto actual_extent = main.size();
    if (!actual_extent) {
        return std::unexpected(std::move(actual_extent.error()));
    }
    if (*actual_extent != *target_extent) {
        return std::unexpected(
            Error{ErrorCode::corruption, "paged staged file extent differs from verified anchor"});
    }
    PageImage bytes;
    for (const auto offset : {std::size_t{0}, kPageBytes}) {
        if (auto read = main.read(offset, bytes); !read) {
            return std::unexpected(std::move(read.error()));
        }
        auto anchor = decode_anchor(bytes);
        if (!anchor) {
            return std::unexpected(std::move(anchor.error()));
        }
        if (*anchor != expected) {
            return std::unexpected(
                Error{ErrorCode::corruption, "paged stage no longer matches verified anchor"});
        }
    }
    return {};
}

} // namespace

/// Reverify staged ownership, synchronize files, then install the destination without replacement.
[[nodiscard]] Result<void> publish_verified_import_stage(const std::filesystem::path& staged_main,
                                                         const std::filesystem::path& destination,
                                                         const Anchor& verified_anchor) {
    bool installed = false;
    try {
        if (!valid_name(staged_main) || !valid_name(destination) ||
            !private_stage_directory(staged_main, destination)) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "paged import requires a private staging subdirectory"});
        }
        for (const auto& path : {destination, wal_name(destination)}) {
            auto status = entry_status(path);
            if (!status) {
                return std::unexpected(std::move(status.error()));
            }
            if (std::filesystem::exists(*status)) {
                return std::unexpected(
                    Error{ErrorCode::conflict, "paged import destination namespace is occupied"});
            }
        }

        NativeFile main;
        auto main_exists = open_private_stage_file(staged_main, main);
        if (!main_exists) {
            return std::unexpected(std::move(main_exists.error()));
        }
        if (!*main_exists) {
            return std::unexpected(Error{ErrorCode::io, "verified paged stage is missing"});
        }
        NativeFile wal;
        auto wal_exists = open_private_stage_file(wal_name(staged_main), wal);
        if (!wal_exists) {
            return std::unexpected(std::move(wal_exists.error()));
        }
        if (*wal_exists) {
            auto extent = wal.size();
            if (!extent) {
                return std::unexpected(std::move(extent.error()));
            }
            if (*extent != 0) {
                return std::unexpected(Error{ErrorCode::conflict, "verified paged stage has a nonempty WAL"});
            }
        }
        if (auto checked = check_stage_extent_and_anchors(main, verified_anchor); !checked) {
            return checked;
        }
        if (auto synced = main.sync(); !synced) {
            return synced;
        }
        if (auto linked = vfs::detail::install_new(staged_main, destination); !linked) {
            return linked;
        }
        installed = true;
        if (auto synced = vfs::detail::sync_parent(destination); !synced) {
            auto failure = std::move(synced.error());
            failure.code = ErrorCode::indeterminate;
            return std::unexpected(std::move(failure));
        }
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{installed ? ErrorCode::indeterminate : ErrorCode::limit, {}});
    } catch (const std::exception& exception) {
        const auto code = installed ? ErrorCode::indeterminate : ErrorCode::io;
        try {
            return std::unexpected(Error{code, std::string("publish paged import: ") + exception.what()});
        } catch (const std::bad_alloc&) {
            return std::unexpected(Error{code, {}});
        }
    }
}

} // namespace glifistore::storage::paged
