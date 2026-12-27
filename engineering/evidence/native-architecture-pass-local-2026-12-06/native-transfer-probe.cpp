// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Substitute only positional native calls in this standalone translation unit.
#include "platform/io_admission.hpp"
#include "platform/target.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

ssize_t probe_pread(int descriptor, void* bytes, std::size_t count, off_t position);
ssize_t probe_pwrite(int descriptor, const void* bytes, std::size_t count, off_t position);

#define pread probe_pread
#define pwrite probe_pwrite
#include "platform/darwin_file.hpp"
#undef pwrite
#undef pread

#include "scratch_directory.hpp"

namespace {
using glifistore::ErrorCode;
using glifistore::platform::detail::DarwinFile;

enum class Operation { read, write };

constexpr off_t kOffset = 18;
constexpr std::array kOriginal{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{5}};
constexpr std::byte kReadByte{42};

struct Step {
    std::size_t prefix;
    ssize_t result;
    int error;
};

struct Script {
    Operation operation = Operation::read;
    std::span<const Step> steps;
    std::span<const std::byte> buffer;
    std::array<std::byte, kOriginal.size()> written{};
    std::size_t consumed = 0;
    int descriptor = -1;
};

Script script{};

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

ssize_t attempt(Operation operation, int descriptor, const void* bytes, std::byte* destination,
                std::size_t count, off_t position) {
    require(descriptor >= 0 && (script.descriptor < 0 || descriptor == script.descriptor),
            "native call retains the admitted descriptor");
    require(script.operation == operation && script.consumed < script.steps.size(),
            "native call selects the expected operation");
    script.descriptor = descriptor;
    const auto& step = script.steps[script.consumed++];
    const auto expected = script.buffer.subspan(step.prefix);
    require(bytes == expected.data() && count == expected.size() &&
                position == kOffset + static_cast<off_t>(step.prefix),
            "native call borrows exactly the untransferred suffix");

    if (step.result > 0 && static_cast<std::size_t>(step.result) <= count) {
        const auto transferred = static_cast<std::size_t>(step.result);
        if (operation == Operation::read) {
            std::ranges::fill(std::span(destination, transferred), kReadByte);
        } else {
            auto written = std::span(script.written).subspan(step.prefix);
            std::ranges::copy(expected.first(transferred), written.begin());
        }
    }
    errno = step.error;
    return step.result;
}

void check(DarwinFile& file, Operation operation, std::span<const Step> steps, std::size_t transferred,
           ErrorCode error, std::string_view message) {
    auto buffer = kOriginal;
    script = Script{operation, steps, buffer};
    const bool reading = operation == Operation::read;
    const auto outcome = reading ? file.read(kOffset, buffer) : file.write(kOffset, buffer);
    require(script.consumed == steps.size(), "the native call sequence matches");
    if (message.empty()) {
        require(outcome.has_value(), "successful progress returns success");
    } else {
        require(!outcome && outcome.error().code == error && outcome.error().message == message,
                "terminal failure retains its exact diagnostic");
    }

    for (std::size_t index = 0; index < buffer.size(); ++index) {
        require(buffer[index] == (reading && index < transferred ? kReadByte : kOriginal[index]),
                "read touches only the reported prefix");
        require(script.written[index] == (!reading && index < transferred ? kOriginal[index] : std::byte{}),
                "write touches only the reported prefix");
    }
}
} // namespace

ssize_t probe_pread(int descriptor, void* bytes, std::size_t count, off_t position) {
    return attempt(Operation::read, descriptor, bytes, static_cast<std::byte*>(bytes), count, position);
}

ssize_t probe_pwrite(int descriptor, const void* bytes, std::size_t count, off_t position) {
    return attempt(Operation::write, descriptor, bytes, nullptr, count, position);
}

int main() {
    const glifistore::test::ScratchDirectory scratch;
    DarwinFile file;
    const auto opened = file.open(scratch.path() / "native-transfer.dat");
    require(opened && *opened, "create a regular native file");

    for (const auto operation : {Operation::read, Operation::write}) {
        const bool reading = operation == Operation::read;
        const std::array completed{Step{0, -1, EINTR}, Step{0, 2, EINVAL}, Step{2, -1, EINTR},
                                   Step{2, 1, EIO}, Step{3, 2, EIO}};
        check(file, operation, completed, kOriginal.size(), ErrorCode::io, {});

        const std::array stalled{Step{0, 2, EIO}, Step{2, 0, EINVAL}};
        check(file, operation, stalled, 2, reading ? ErrorCode::corruption : ErrorCode::io,
              reading ? "truncated database file" : "zero-length database write");
        const std::array oversized{Step{0, 2, EIO}, Step{2, 4, EINTR}};
        check(file, operation, oversized, 2, ErrorCode::io,
              reading ? "native read exceeded its requested count"
                      : "native write exceeded its requested count");
        const std::array failed{Step{0, 2, EIO}, Step{2, -1, EACCES}};
        const std::string diagnostic =
            (reading ? "read database file: errno " : "write database file: errno ") + std::to_string(EACCES);
        check(file, operation, failed, 2, ErrorCode::io, diagnostic);
    }
    std::cout << "Both contiguous modes passed exact retry, short-progress and failure checks\n";
}
