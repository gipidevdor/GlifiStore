# Local C++23 policy and concurrency verification

Date: 2026-11-29. Scope: local macOS arm64 prototype verification, not release
acceptance, SQL conformance, certification or platform durability qualification.
All full-product and assurance gates remain open.

`environment.log` identifies the native compiler, OS, tools and base commit.
The tested working tree includes the changes recorded by `SOURCE_SHA256SUMS`;
the base commit alone does not identify these uncommitted sources.
`SHA256SUMS` covers retained campaign artifacts. Earlier campaigns are historical
evidence and are not silently extended to these changes.

## Configuration and outcomes

The campaign reused one Ninja `build/` tree, reconfiguring between ASan/UBSan and
ThreadSanitizer. The instrumentations were never enabled together. Owned targets
compiled as C++23 with extensions disabled and fatal warnings, including conversion,
shadowing, old-style casts and unchecked nodiscard results.

| Check | Observed result |
| --- | --- |
| Positive public API/C++23 compile probe | Passed |
| Ignored `Database::open` negative compile probe | Rejected with `-Werror,-Wunused-result`, as required |
| ASan + UBSan native CTest campaign | 20/20 passed |
| ThreadSanitizer native CTest campaign | 20/20 passed |
| Installed-package consumer | 1/1 passed with each instrumentation |
| C++23 policy checker | Self-tests and 35-source repository scan passed |
| Pinned clang-format 21.1.8 | Format and format-check passed |
| Workflow static check | actionlint passed; hosted jobs were not run by this campaign |
| Traceability and generated status | Validated; gates remain open |

Commands, from the repository root:

```sh
cmake --preset sanitizers -G Ninja
cmake --build --preset sanitizers
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ctest --preset sanitizers
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
cmake --preset tsan
cmake --build --preset tsan
TSAN_OPTIONS=halt_on_error=1 ctest --preset tsan
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
scripts/dev.sh format
scripts/dev.sh format-check
actionlint
build/glifistore_assurance . --write-generated
build/glifistore_assurance .
```

Both final instrumentations cover the last checker-only source-form regression
fix. `build-tsan.log` records the initial TSan build; `build-tsan-final.log` records
the subsequent checker rebuild before `tests-tsan.log`. The final ASan/UBSan
rebuild and run then cover the same frozen C++ sources.
Configure output saying `GLIFISTORE_IGNORED_RESULT_COMPILES - Failed` is the intended
negative result; `compiler-negative.log` retains compiler diagnostic excerpts.
`build-policy-inventory-negative.log` preserves an intermediate build rejection:
the API inventory initially expected one executor overload while the implementation
had two. Updating the explicit contract inventory restored the build. This was a
tool contract mismatch, not a passing check or a database runtime failure.

## Exercised requirements

- **GFS-CPP-POLICY-001:** expected alias and public API inventory, nodiscard checks,
  forbidden allocation/termination symbols, comment/literal exclusion, combined
  attributes, malformed lexical input and LF/CRLF continuation regressions. The
  checker runs in the default build and CTest; its lexical limits remain explicit.
- **GFS-CONC-PUB-001:** immutable pin lifetime, moved prepared tokens, expected
  preparation failures, deterministic paused-hazard saturation/reclamation in a
  two-slot instantiation, and concurrent reader/publication stress. Tests assert
  lock-free native metadata for this target; they do not establish lock-free
  shared ownership, reclamation or complete database operations.
- **GFS-CONC-QUEUE-001:** bounded FIFO, full rejection without moving input,
  non-power-of-two wrap, move-only lifetimes and 100,000-item concurrent transfer.
- **GFS-PARALLEL-001:** actual two-participant overlap, exactly-once indices,
  serial/zero/limit cases, worker bounds, 2,000 successive batches, borrowed
  move-only and const-callable lifetimes, null function pointers, recursive/busy
  rejection, callback-error translation after quiescence and executor reuse.
  Engine tests compare serial and parallel consolidation, mixed base/delta input,
  owning outputs and pinned older generations.
- **GFS-MOVE-001:** const SELECT parity without source mutation, owned result
  lifetime, staged simultaneous UPDATE, failed-assignment preservation and typed
  row access through expected borrowed const references, including invalid index,
  wrong type, NULL and reference identity.

## Limits and residual risks

Barrier-controlled cases exercise identified schedules; stress remains dependent
on the OS scheduler. Sanitizer success is not exhaustive weak-memory exploration,
a proof of race freedom, starvation freedom or bounded wall-clock latency.
The source checker is not a C++ semantic analyzer/preprocessor or a qualified tool.
Manual review remains required for ownership, result handling, new fallible APIs,
overflow, thread safety and exceptional resource paths.

The executor borrows callable state until all workers acknowledge completion.
Its control plane can block. The first captured callback exception can determine
`limit` versus `execution` according to scheduling; no deterministic failed-task
index is promised. Complete allocation-failure translation and fault matrices,
aggregate snapshot-retention bounds and per-record MVCC remain open.

Commit and storage I/O remain serialized; the `.gsdb` snapshot/WAL format is
unchanged. DML still clones private candidate catalogs, and mixed column/delta
SELECT still materializes rows. Consolidation remains explicit. General parallel
SQL, background consolidation, SIMD, indexes and the complete macOS product are
not established by this campaign. No external comparison or speedup was measured.

Temporary test databases were bounded and removed by their owning tests. The
regenerable build tree and campaign scratch are removed after retaining evidence;
active toolchains and project files are preserved.
