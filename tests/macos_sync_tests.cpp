// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// This target is one translation unit and links no ordinary Storage/Engine
// definitions. Preinclude every backend dependency before substituting only the
// two native sync calls; production binaries receive no hook or altered class.
#include "glifistore/error.hpp"
#include "platform/io_admission.hpp"
#include "platform/target.hpp"

#include <array>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

int glifistore_test_fcntl(int descriptor, int command, ...);
int glifistore_test_fsync(int descriptor);

#define fcntl glifistore_test_fcntl
#define fsync glifistore_test_fsync
#include "platform/darwin_file.hpp"
#undef fsync
#undef fcntl

namespace {

static_assert(glifistore::platform::kOperatingSystem == glifistore::platform::OperatingSystem::macos);
static_assert(glifistore::platform::kFileSync == glifistore::platform::SyncPrimitive::full_fsync);

enum class Request { full_sync, file_sync };

struct Outcome {
    Request request;
    int returned;
    int error;
};

struct Script {
    std::span<const Outcome> outcomes;
    std::size_t calls = 0;
    std::size_t full_calls = 0;
    std::size_t ordinary_calls = 0;
    int descriptor = -1;
    bool unexpected = false;
};

Script script;

// Fixed-size borrowed scripts and counters allocate nothing in the native-call
// substitute. The enclosing test owns the script throughout every sync attempt.
int attempt(Request request, int descriptor, bool valid_command = true) {
    if (request == Request::full_sync) {
        ++script.full_calls;
    } else {
        ++script.ordinary_calls;
    }
    if (script.calls == 0) {
        script.descriptor = descriptor;
    }
    const auto index = script.calls++;
    if (!valid_command || descriptor < 0 || descriptor != script.descriptor ||
        index >= script.outcomes.size() || script.outcomes[index].request != request) {
        script.unexpected = true;
        errno = EIO;
        return -1;
    }
    errno = script.outcomes[index].error;
    return script.outcomes[index].returned;
}

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

struct Scratch {
    std::filesystem::path directory;

    /// Reserves a private directory for this fixture.
    Scratch() {
        const char* configured = std::getenv("GLIFISTORE_TEST_DIRECTORY");
        const char* home = std::getenv("HOME");
        require(configured || home, "configure a native sync test directory");
        const auto root = configured ? std::filesystem::path(configured)
                                     : std::filesystem::path(home) / ".cache/glifistore-tests";
        directory = root / ("macos-sync-" +
                            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        require(std::filesystem::create_directories(directory), "create unique sync scratch");
    }

    /// Removes the private fixture directory after its handles are released.
    ~Scratch() {
        // A test teardown failure must not replace its original assertion result.
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};

/// Checks sync consumes exactly the expected native call sequence on one live descriptor.
void verify_script(std::size_t full_calls, std::size_t ordinary_calls) {
    require(!script.unexpected && script.calls == script.outcomes.size(),
            "sync consumes exactly the expected native call sequence on one live descriptor");
    require(script.full_calls == full_calls && script.ordinary_calls == ordinary_calls,
            "sync does not substitute a weaker request or issue redundant calls");
}

/// Checks EINTR repeats the full request until success.
void full_request_contract(const std::filesystem::path& path) {
    glifistore::platform::detail::DarwinFile file;
    const auto opened = file.open(path);
    require(opened && *opened, "create native sync fixture");

    for (const int returned : {0, 7}) {
        const std::array outcomes{Outcome{Request::full_sync, returned, EIO}};
        script = Script{outcomes};
        const auto result = file.sync();
        require(result.has_value(), "any nonnegative full-sync result succeeds despite stale errno");
        verify_script(1, 0);
    }

    const std::array interrupted{Outcome{Request::full_sync, -1, EINTR},
                                 Outcome{Request::full_sync, -1, EINTR}, Outcome{Request::full_sync, 0, 0}};
    script = Script{interrupted};
    const auto retried = file.sync();
    require(retried.has_value(), "EINTR repeats the full request until success");
    verify_script(3, 0);

    for (const int error : {EIO, EINVAL, ENOTSUP, EBADF, ENOSPC}) {
        const std::array outcomes{Outcome{Request::full_sync, -1, error}};
        script = Script{outcomes};
        const auto result = file.sync();
        require(!result && result.error().code == glifistore::ErrorCode::io,
                "terminal full-sync failure is a checked I/O error");
        require(result.error().message.starts_with("fully synchronize database file: errno ") &&
                    result.error().message.ends_with(std::to_string(error)),
                "full-sync error retains operation and native error context");
        verify_script(1, 0);
    }

    const std::array interrupted_error{Outcome{Request::full_sync, -1, EINTR},
                                       Outcome{Request::full_sync, -1, EIO}};
    script = Script{interrupted_error};
    const auto failed = file.sync();
    require(!failed && failed.error().code == glifistore::ErrorCode::io,
            "a terminal error after interruption cannot become success or fallback");
    verify_script(2, 0);
}

/// Checks that directory sync failure remains a checked contextual I/O error.
void directory_contract(const std::filesystem::path& path) {
    const std::array outcomes{Outcome{Request::file_sync, -1, EINTR}, Outcome{Request::file_sync, 0, 0}};
    script = Script{outcomes};
    const auto result = glifistore::platform::detail::darwin_sync_parent(path);
    require(result.has_value(), "directory synchronization retains fsync and EINTR retry");
    verify_script(0, 2);
    require(::fcntl(script.descriptor, F_GETFD) == -1 && errno == EBADF,
            "successful directory sync releases its native descriptor");

    const std::array failure{Outcome{Request::file_sync, -1, EIO}};
    script = Script{failure};
    const auto failed = glifistore::platform::detail::darwin_sync_parent(path);
    require(!failed && failed.error().code == glifistore::ErrorCode::io &&
                failed.error().message.starts_with("synchronize database directory: "),
            "directory sync failure remains a checked contextual I/O error");
    verify_script(0, 1);
    require(::fcntl(script.descriptor, F_GETFD) == -1 && errno == EBADF,
            "failed directory sync also releases its native descriptor");
}

} // namespace

/// Routes an intercepted full-sync request into the fault script.
int glifistore_test_fcntl(int descriptor, int command, ...) {
    return attempt(Request::full_sync, descriptor, command == F_FULLFSYNC);
}

/// Routes an intercepted ordinary sync request into the fault script.
int glifistore_test_fsync(int descriptor) {
    return attempt(Request::file_sync, descriptor);
}

/// Runs full synchronization, interruption and native diagnostic witnesses.
int main() {
    try {
        const Scratch scratch;
        full_request_contract(scratch.directory / "file.gsdb");
        directory_contract(scratch.directory / "file.gsdb");
        std::cout << "macOS full-sync control-flow contract passed; synthetic native results only\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
