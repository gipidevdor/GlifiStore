# Native dead-code verification

The selected CMake branches followed a mandatory native macOS admission.
Removing the MSVC options and the duplicate Metal guard leaves the
configured compiler probes and the unsupported-platform rejection in place.

The fixed-width SELECT result fits its byte limit whenever it fits the
cell limit. The compile-time assertion checks that relationship. The
materialized-row adapter takes only a span, matching every existing call.
Darwin closes the descriptor once at destruction and uses the SDK's
`EWOULDBLOCK` name for lock contention. V3 still checks file limits and
propagates errors from native file installation and synchronization.

The local run used macOS 27.2.1 (26B131), Apple M4 arm64, Apple Clang
21.0.0 (clang-2100.4.1.1), SDK 27.2 and clang-format 21.1.8. The
verification used a detached worktree from `af0d1fe` with the working
changes and a snapshot of the concurrent v3 sources. The sanitizer profile
passed 65 tests, including the three Metal tests, both fault campaign
partitions and the SQL reference comparisons. The installed consumer and
three optional reference benchmark smoke tests also passed. The log
records the commands and outcomes. [Native verification](verification.log)
