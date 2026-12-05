// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <csignal>

namespace glifistore::platform {

/// Let the CLI observe broken-pipe writes through its checked streams.
[[nodiscard]] inline bool configure_cli_pipe_errors() noexcept {
    return std::signal(SIGPIPE, SIG_IGN) != SIG_ERR;
}

} // namespace glifistore::platform
