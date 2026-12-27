# Native I/O diagnostic exhaustion

The new witnesses exercise checked VFS rejection before transfer, a positive
read prefix followed by EOF, and a synthetic full sync with EINTR followed by
EIO. Allocations are rejected in the test thread after fixture preparation.
The VFS witness compares canary bytes, transferred prefix, error categories
and retained ownership. The full-sync witness checks exactly two calls with
zero weaker requests, the empty-message I/O result and successful reuse of
its descriptor. The existing native-call cases verify captured errno text
when its diagnostic can allocate.

The `prior-*.log` results use the new witness sources with the preceding
unmodified backend from the native Core Guidelines evidence. Both programs
exited 1 after the test runner printed `std::bad_alloc`. The same witnesses
exit 0 with the current backend. Ordinary VFS and synthetic sync pass in
native Release and ASan/UBSan. Instrumented VFS passes with ASan/UBSan.
The synthetic sync observations concern call order and reported outcomes.

Reproduce from the source root using `/usr/bin/c++` with these common flags.

    -std=c++23 -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow
    -Wold-style-cast -Wimplicit-fallthrough -Werror=unused-result
    -Iinclude -Isrc -Itests

Compile `tests/vfs_tests.cpp` and `tests/macos_sync_tests.cpp` as separate
executables. The two Release compilations also use `-O2 -DNDEBUG`.
The sanitizer compilations use `-fsanitize=address,undefined
-fno-omit-frame-pointer` and the instrumented VFS build additionally uses
`-DGLIFISTORE_VFS_FAULT_TESTING=1`. Run each using a private scratch parent
through `GLIFISTORE_TEST_DIRECTORY`. Set `ASAN_OPTIONS=halt_on_error=1`
and `UBSAN_OPTIONS=halt_on_error=1` for the sanitizer runs.

`SOURCE_SHA256SUMS` records the changed engine headers, witness sources and
corresponding model. The adopted project formatter is clang-format 21.1.8.
