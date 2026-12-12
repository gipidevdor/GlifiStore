# Native verification of opt-in parallel loops

## Scope

The engine adds opt-in bounded work for eligible SELECT counts, consolidation
row ranges and full-snapshot page discovery. One database-owned executor
sets the participant bound. The C++23 source policy tool also accepts a
bounded opt-in job count. The reviewed state transitions are recorded in the
[SELECT model](../../../docs/spec/models/parallel-select-scans.md),
[consolidation model](../../../docs/spec/models/parallel-consolidation-ranges.md),
[snapshot model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/parallel-snapshot-page-discovery.md)
and [tooling model](../../../docs/spec/models/frontend-tooling.md).

The review considered ordered SQL binding and evaluation, catalog and page
codecs, storage recovery, publication, the CLI, build tools and native tests
and benchmarks. The chosen work has stable inputs and disjoint outputs or
an exact integer reduction. SQL evaluation consumes shared work and result
budgets in encounter order, evaluates both operands of `AND` and `OR` in order
and preserves sequential arithmetic for `SUM`. Lexing, parsing, B+tree mutation
and WAL replay carry forward position, mutation or failure state. Native I/O keeps its caller and fault
observer. Test scripts, process-global reference limits and paired benchmark
execution require their existing isolation and measurement order. Small
column blocks already use local instruction-level parallelism where supported.

## Reproduction

Platform is macOS 27.2.1 (26B131), native arm64 Apple M4 with Apple Clang
21.0.0 (clang-2100.4.1.1), SDK 27.2, C++23 and clang-format 21.1.8. The task reused its
checkout build tree for both sanitizer profiles.

```sh
task_scratch=$(mktemp -d "${TMPDIR%/}/glifistore-parallel-checks.XXXXXXXX")
trap 'rmdir "$task_scratch"' EXIT
export GLIFISTORE_TEST_DIRECTORY="$task_scratch"
scripts/dev.sh format
scripts/dev.sh format-check
scripts/dev.sh verify
scripts/dev.sh races
TSAN_OPTIONS=halt_on_error=1 build/glifistore_cpp23_policy --jobs 4 .
cmake -P scripts/check-documentation.cmake
```

An initial integration run reached the mandatory format gate during concurrent
edits. The first complete ASan/UBSan run exposed a change to the internal
materialization caller's admission. The fix preserved that caller's argument
contract, introduced a separate argument for scans, and added a count witness
with the shared executor held busy. A transient assurance check also ran before
an independently added evidence record and its generated status were complete.

## Native results

- All 49 ASan/UBSan tests and the installed package consumer passed. SQL
  witnesses covered one and sixteen participants, threshold rejection, uneven
  intervals, NULL and TEXT, budget parity, pinned snapshots and pre-admission
  busy fallback. Range consolidation covered one, two and sixteen participants,
  competing schedules, mixed base and delta rows, and reopening.
  [Suite](asan-ubsan.log) [Installed consumer](installed-consumer.log)
- The snapshot test compared the ordered native events and the main and WAL
  bytes across the serial and three-participant configurations. It exercised
  growth, zero padding, shrink, sparse changes and cuts before a WAL frame,
  after WAL sync and in a partial main-page write. Reopen observed the
  expected complete old or new snapshot.
- All nine tests in the final TSan profile passed, and the parallel policy
  tool checked 102 files under TSan. The initial TSan run and one targeted retry
  reported `database is already open` for the file-backed witness while using
  scratch inside the checkout. The error came from open admission and carried
  no race report. After adding phase diagnostics, 32 direct repetitions at
  that scratch location passed, as did a final full run using system temporary
  scratch. The cause of the intermittent lock rejection remains unresolved.
  [Final suite](tsan.log) [Initial suite](tsan-first-run.log)

The policy tool's serial and explicit `--jobs N` modes for N from one through
four were compared byte-for-byte on stdout, stderr and process exit status.
The repository passed for all modes. A temporary root with `include/` and
`src/` contained two source-rule violations in `00_a.cpp` and `30_z.cpp`.
All modes reported the two in that order and exited 1. Adding an unclosed
comment in `10_first.cpp` and an unclosed string in `20_second.cpp` caused
all modes to report only the earlier lexing failure and exit 2. A sparse
`05_too_big.cpp` file of 8,388,609 bytes then took precedence and also exited
2. The arguments `0`, `5`, `-1`, `1x`, the empty string, and
`18446744073709551616` all returned usage and exit 2.

The verification scope is functional equivalence and local race detection.
Performance tuning across workloads and platforms and exhaustive scheduling
and allocation failure coverage remain open.
