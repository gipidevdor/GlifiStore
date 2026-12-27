# Local macOS integration campaign — 2026-11-29

Scope: the new relational architectural prototype. This campaign does not accept
any release gate or the complete macOS product milestone. Old GlifiStore evidence
is not inherited.

## Configuration

- macOS 27.2.1 (26B131), arm64.
- Apple clang 21.0.0 (clang-2100.4.1.1), C++23, CMake 4.5.0, Ninja.
- Debug with `GLIFISTORE_SANITIZERS=ON`: AddressSanitizer and UndefinedBehaviorSanitizer.
- clang-format 21.1.8, 35 native source files.
- Tests create bounded databases beneath `GLIFISTORE_TEST_DIRECTORY` in the user's
  cache, then remove their directories. The task's build and scratch trees are removed
  after retaining these logs.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON -DGLIFISTORE_SANITIZERS=ON
scripts/dev.sh format
scripts/dev.sh format-check
cmake --build build --parallel 4
GLIFISTORE_TEST_DIRECTORY="$HOME/Library/Caches/glifistore-tests" \
  ctest --test-dir build --output-on-failure --parallel 3
```

## Results

Final result: **11/11 CTest suites passed**, 1.71 seconds, with no ASan/UBSan report.
The suites cover bounded memory and codecs, exact scalar types, SQL syntax,
parameter binding, catalog corruption/truncation, snapshot/WAL recovery, page
allocation and pinned LRU frames, SQL operations, statement atomicity, immutable
snapshots, coarse write conflicts and explicit consolidation.

An installed CMake package was consumed by a separate C++23 application using
`find_package(GlifiStore CONFIG REQUIRED)` and `GlifiStore::Engine`. Its compile,
link and execution succeeded. CLI reopen of a `.gsdb` file returned `16.5` and `2`
for `SUM(value), COUNT(*)`, matching the prior inserts and consolidation.

## Failed attempt and correction

The first integrated run passed 10/11 suites. `engine` failed on the first bound
INSERT with `SQL parameter count mismatch`. The private helper named `bind` was
silently displaced by `std::bind` through argument-dependent lookup. The helper
and all uses were renamed `bind_expression`; direct parameterized INSERT/SELECT,
missing/extra parameter and public API regressions were added. The final combined
run passed. The original failed output is retained in `tests-first.log`.

Independent API review also reproduced unsigned parameters binding as BOOLEAN and
range arguments selecting a variadic scalar overload. Checked unsigned conversion
and constrained overloads now have integration regressions, including overflow,
vector, array and mutable/const span inputs. Completed transactions release their
snapshot and file-owner pins; a reopen regression covers that resource boundary.

## Limits

No full SQL conformance, cost optimizer, B+Tree/Hash/ART, SIMD acceleration,
record-level MVCC, automatic placement, background compaction or performance target
is established. The Foundation pager is independent of the SQL snapshot container;
its mutable writes are not transaction-WAL protected. Fault coverage is bounded;
physical power loss, arbitrary I/O/OOM schedules, MC/DC, tool qualification and
independent certification verification remain open. No DAL or DO-178C compliance
is assigned. CI results after the push are not part of this local campaign.

`SOURCE_SHA256SUMS` identifies the final native sources, grammar, CMake inputs and
assurance catalog. `SHA256SUMS` identifies retained log bytes and that manifest.
