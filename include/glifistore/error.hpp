#pragma once

#include <cstddef>
#include <expected>
#include <string>

namespace glifistore {

enum class ErrorCode {
    syntax,
    unsupported,
    invalid_argument,
    constraint,
    conflict,
    io,
    corruption,
    busy,
    limit,
    closed,
    indeterminate,
    execution
};

struct Error {
    ErrorCode code;
    std::string message;
    std::size_t offset = 0;
};

template <typename T> using Result = std::expected<T, Error>;

} // namespace glifistore
