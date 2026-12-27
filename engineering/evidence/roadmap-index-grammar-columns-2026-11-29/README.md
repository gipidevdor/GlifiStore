# Native verification of index pages, BNF import and column pruning

Baseline `fa5d2501c4dce3e3122fa57cac192282c73ad6bd`.
Implementation `b6e1b544136147368a31b9029519d250132fcfff`.
Apple M4 with 16 GiB RAM, macOS 27.2.1 (26B131) arm64, APFS, Apple Clang
21.0.0, C++23, CMake 4.5.0, Ninja and clang-format 21.1.8.
[Source hashes](SOURCE_SHA256SUMS)

## Completed component checks

- Slotted leaf pages encode exact little-endian bytes, validate geometry and
  support lookup, insertion, erasure, split, merge and redistribution.
  The ordered reference test covers 1,200 operations over four geometries.
- Branch pages preserve lower fences through deterministic byte-balanced
  promotion. The lookup oracle compares every probe with the expected
  record or absence through two split leaves and a reopened pager, with
  a one-frame pool. Negative cases include malformed bytes, invalid height,
  a missing child, a branch cycle and a separately pinned frame.
- The pinned SQL/Foundation BNF imports 15,265 ordered nodes. Tests check
  fixtures with exact source spans, opaque semantic markers and two independent
  generation directories. An independent XML comparison also checked node
  kinds, parent relationships, source byte spans, attributes and decoded text
  across the pinned input. The audit report matches the prior version byte
  for byte. [Generated artifact digests](grammar-artifacts.log)
- BIGINT column bounds preserve NULL and inclusive range behavior, delta rows,
  logical execution-work limits, pinned snapshots and canonical v2 encoding.
  An independent CLI exchange reopened a consolidated v2 table from either
  revision in the other revision, appended one row and verified exact results
  on reopen. Each original writer seeded ordered `(id, score) = (i, i)` for
  `i` from 1 to 256 in a HYBRID table, then consolidated. The other process
  checked total COUNT, `score > 512` and `score = 256`, appended
  `(257, 1024)`, and the original revision checked the same counts again.
  [Two-way v2 exchange](v2-compatibility.log)

## Matched native column pruning experiment

Both revisions build Release `-O3 -DNDEBUG`. Link the same C++23 probe
with the static Engine, Grammar, Storage and Foundation libraries from each
revision. Run each probe with a new file path inside owned scratch. Alternate
variant order and evaluator order across seven pairs. Each process checks
every result, including the warmup, and records 40 completed queries per
timed phase. Reopen uses a recently written 50,000-row, two-BIGINT-column
fixture. Each process records one memory consolidation and one reopen in each
evaluator mode. The scalar reference opts into parallel query preparation with
one worker. It evaluates rows without pruning or materialization.

```sh
cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DBUILD_TESTING=OFF
cmake --build "$build" --parallel 5 --target glifistore_engine
/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -I"$source/include" "$probe_source" \
  "$build/libglifistore_engine.a" "$build/libglifistore_grammar.a" \
  "$build/libglifistore_storage.a" "$build/libglifistore_foundation.a" \
  -pthread -o "$probe"
/usr/bin/time -l "$probe" "$scratch/new-fixture.gsdb" borrowed-first
```

| Phase | Baseline median (ms) | Optimized median (ms) |
| --- | ---: | ---: |
| Borrowed SELECT, whole base excluded | 4.151688 | 0.002488 |
| Scalar reference SELECT, same excluded condition | 4.082473 | 4.024795 |
| Borrowed SELECT, one row survives | 3.665495 | 3.571753 |
| Borrowed SELECT, arithmetic predicate | 5.398520 | 5.292991 |
| Consolidation in memory | 1.800041 | 1.973416 |
| File reopen in borrowed mode | 1.302042 | 1.371333 |

Query times are medians of process-level means. The 14 whole-process memory
observations span setup, persistence, reopen, consolidation and both evaluators.
Their median peak RSS was 12.984 MiB before and 12.969 MiB after, with overlapping
ranges. Per-query memory use remains unmeasured. The observed win applies to a
predicate excluding an entire resident base segment. Construction and file reopen
were slower in this fixture. [Raw measurements](https://github.com/gipidevdor/GlifiStore/blob/cb147ad466df95deb53ef36e8ab38bc8205ce82f/engineering/evidence/roadmap-index-grammar-columns-2026-11-29/raw-observations.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/cb147ad466df95deb53ef36e8ab38bc8205ce82f/engineering/evidence/roadmap-index-grammar-columns-2026-11-29/performance-summary.json) · [Process RSS](https://github.com/gipidevdor/GlifiStore/blob/cb147ad466df95deb53ef36e8ab38bc8205ce82f/engineering/evidence/roadmap-index-grammar-columns-2026-11-29/process-rss.csv) · [Probe source](probe.cpp)

## Integrated verification

The single Ninja build tree was reused for separate native ASan/UBSan and
ThreadSanitizer configurations. ASan/UBSan used CMake Debug, the optional external
comparison with reference engine version 3.54.1, fatal sanitizer settings and three CTest jobs.
TSan used Debug, external comparison disabled, the `glifistore_race_checks`
target and the concurrency CTest label with `TSAN_OPTIONS=halt_on_error=1`.
All 46 ASan/UBSan tests, six TSan tests and the installed CMake consumer passed.
The v2 fault matrix covered 380 returned errors, 304 process cuts and 328
sampled transfer prefixes. The C++23 policy checked 56 owned source files.
The integration build after the formatting commits (`6848ed103af90111b8ec527be51e4de6ea6e0ea9`)
passed all 48 ASan/UBSan tests with the mandatory format gate enabled.

- [ASan/UBSan](asan-tests.log)
- [TSan](tsan-tests.log)
- [Indexed pager and fault witnesses](storage-witnesses.log)
- [Installed CMake consumer](install-consumer.log)
- [Pinned formatting](format.log)
- [Integrated ASan/UBSan with the formatting gate](combined-tests.log)
- [Integrated pinned formatting](format-gate.log)
- [C++23 policy](cpp23-policy.log)
- [Assurance metadata check](assurance.log)

Remaining work includes WAL-backed SQL indexes and recursive tree updates,
semantic lowering of the official grammar, multi-segment column statistics,
lazy reopen and native platform and durability qualification.
