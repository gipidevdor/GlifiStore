// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/error.hpp"

#include <cerrno>
#include <crt_externs.h>
#include <csignal>
#include <new>
#include <span>
#include <spawn.h>
#include <string>
#include <sys/wait.h>
#include <vector>

namespace glifistore::platform {

/// The process-loss child stops at its checked fixture boundary. A normally
/// resumed child has not experienced the planned loss and must report failure.
[[nodiscard]] inline Result<void> benchmark_process_loss_stop() {
    if (std::raise(SIGSTOP) != 0) {
        return std::unexpected(Error{ErrorCode::io, "cannot stop process-loss child"});
    }
    return std::unexpected(Error{ErrorCode::execution, "process-loss child resumed unexpectedly"});
}

/// Launch the explicit executable without a shell. Only a stopped, still-owned
/// child receives the destructive fault stimulus, after which it is reaped.
/// The caller owns the private fixture and the overall process-group deadline.
[[nodiscard]] inline Result<void> benchmark_interrupt_child_process(std::span<std::string> arguments) try {
    if (arguments.empty() || !arguments.front().starts_with('/')) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "child executable must be absolute"});
    }
    std::vector<char*> native_arguments;
    native_arguments.reserve(arguments.size() + 1);
    for (auto& argument : arguments) {
        if (argument.contains('\0')) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "child argument contains a NUL"});
        }
        native_arguments.push_back(argument.data());
    }
    native_arguments.push_back(nullptr);
    pid_t child = 0;
    const int spawned = posix_spawn(&child, arguments.front().c_str(), nullptr, nullptr,
                                    native_arguments.data(), *_NSGetEnviron());
    if (spawned != 0) {
        return std::unexpected(Error{ErrorCode::io, "cannot spawn benchmark child"});
    }
    int status = 0;
    pid_t waited = 0;
    // The runner's bounded deadline applies to both processes; interruptions
    // of this blocking wait cannot transfer ownership of the child.
    do {
        waited = waitpid(child, &status, WUNTRACED);
    } while (waited == -1 && errno == EINTR);
    if (waited != child || !WIFSTOPPED(status)) {
        return std::unexpected(Error{ErrorCode::execution, "benchmark child did not reach a stopped state"});
    }
    const bool expected_stop = WSTOPSIG(status) == SIGSTOP;
    if (kill(child, SIGKILL) != 0) {
        return std::unexpected(Error{ErrorCode::io, "cannot interrupt stopped benchmark child"});
    }
    do {
        waited = waitpid(child, &status, 0);
    } while (waited == -1 && errno == EINTR);
    if (waited != child || !expected_stop || !WIFSIGNALED(status) || WTERMSIG(status) != SIGKILL) {
        return std::unexpected(
            Error{ErrorCode::execution, "benchmark child interruption did not match plan"});
    }
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace glifistore::platform
