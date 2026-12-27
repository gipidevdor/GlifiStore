// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <csignal>
#include <unistd.h>

namespace glifistore::platform {

/// Let the CLI observe broken-pipe writes through its checked streams.
[[nodiscard]] inline bool configure_cli_pipe_errors() noexcept {
    return std::signal(SIGPIPE, SIG_IGN) != SIG_ERR;
}

[[nodiscard]] inline bool cli_stdout_is_terminal() noexcept {
    return ::isatty(STDOUT_FILENO) == 1;
}

[[nodiscard]] inline bool cli_stderr_is_terminal() noexcept {
    return ::isatty(STDERR_FILENO) == 1;
}

} // namespace glifistore::platform
