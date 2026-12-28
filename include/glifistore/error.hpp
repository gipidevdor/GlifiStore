// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief Recoverable error codes and the Result type.

#pragma once

#include <cstddef>
#include <expected>
#include <new>
#include <string>
#include <string_view>

namespace glifistore {

/// @brief Categories for recoverable operation errors.
/// @ingroup api_values
enum class ErrorCode {
    syntax,           ///< Invalid SQL or grammar input.
    unsupported,      ///< Feature, format, or platform capability is unavailable.
    invalid_argument, ///< Input value, argument, or type violates the operation contract.
    constraint,       ///< A database constraint would be violated.
    conflict,         ///< A transaction dependency or expected generation has changed.
    io,               ///< An input or output operation failed.
    corruption,       ///< Stored bytes failed format or integrity checks.
    busy,             ///< A lock or bounded concurrent resource is unavailable.
    limit,            ///< A size, capacity, work, or allocation bound was reached.
    closed,           ///< The required handle or transaction is inactive.
    indeterminate,    ///< Persistence outcome is uncertain. Reconcile the affected file pair.
    execution,        ///< Evaluation or operation execution failed.
    cancelled,        ///< A caller withdrew a SELECT at a checked boundary.
    timed_out         ///< A SELECT missed its monotonic deadline at a checked boundary.
};

/// @brief Details of a recoverable operation failure.
/// @ingroup api_values
struct Error {
    ErrorCode code;         ///< Category for programmatic handling.
    std::string message;    ///< Diagnostic text for humans.
    std::size_t offset = 0; ///< Zero-based input byte position when the operation reports one.
};

/// @brief Holds a successful value or a recoverable Error.
/// @ingroup api_values
/// @tparam T Success value type. Use `void` for operations without a value.
///
/// Check the result before reading its value or error. Standard allocations
/// can still throw unless the operation's contract handles them.
template <typename T> using Result = std::expected<T, Error>;

namespace detail {

/// Attach a short static diagnostic while preserving the selected category under allocation failure.
[[nodiscard]] inline std::unexpected<Error> failure_with_optional_text(ErrorCode code,
                                                                       std::string_view message) noexcept {
    try {
        return std::unexpected(Error{code, std::string(message)});
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{code, {}});
    }
}

} // namespace detail

} // namespace glifistore
