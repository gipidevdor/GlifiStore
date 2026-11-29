# Native snapshot fault and commit-cost campaign

The starting revision was `9db2024ff2fc7651563732e1031409fc903f2e4d`.
This campaign exercised a working tree that also contained a concurrent SQL,
CLI, catalog and pager increment. [SOURCE_SHA256SUMS](SOURCE_SHA256SUMS) identifies
the implementation, test, grammar and build inputs; inventories before and after
the final campaigns matched. It does not identify an immutable committed tree or
establish build reproducibility. [Environment](environment.log) records the host
and tools. All release gates remain open.

## Results and scope

- [ASan/UBSan](asan-tests.log): 23/23 CTest checks passed, including the fault
  matrix, independent wire-format checks and checksum-valid invalid extent cases.
  Fatal-warning compilation and the 37-source policy check passed in
  [the build](asan-build.log). The [installed-package consumer](install-consumer.log)
  also passed.
- [TSan](tsan-tests.log): four concurrency checks passed in a separate configuration.
- [Fault trace](coverage-test-trace.log): 508 injected cases passed, comprising
  294 returned errors and 214 abrupt process exits. The 208 sampled-prefix cases
  are included in those counts. The successful controls, preflight rejection and
  nine checksum-valid malformed-extent cases are additional checks, not extra
  injected cases.
- [Static analysis](analyze-final.log): the scoped campaign passed after an explicit
  positive-row-width guard was added to catalog decoding. The
  [first rejected run](analyze-first-rejected.log) is retained: the analyzer could
  not infer that schema validation makes the minimum width positive. The local
  guard documents and checks the division prerequisite; no broad suppression was
  introduced. The scope comprises 12 ordinary production and four instrumented
  translation units, not every repository translation unit.
- [SQL frontend](fuzz-sql_frontend.log) and
  [catalog decoder](fuzz-catalog_decoder.log): each completed 10,000 libFuzzer
  executions with seed 475344, 4 KiB maximum input, 20-second time cap and
  ASan/UBSan, using the complete LLVM 23 compiler/runtime.
- [Coverage](coverage/summary.txt): all 23 native checks passed and produced 17
  separate executable reports with no merge/export/report diagnostics. Reports
  share source files; their percentages must not be added or averaged.
- [Formatting](format.log): the pinned clang-format 21.1.8 write/check passed.
  [Final checks](final-checks.log) record benchmark self-tests, CSV delivery,
  scratch cleanup, source-hash verification and metadata validation.

The private observer is compiled only into the fault variant. The
[fault link command](fault-link-command.log) links Grammar/Foundation and the
instrumented engine, excluding ordinary Storage/Engine. The
[ordinary symbol search](normal-hook-symbols.log) returned no observer/TLS names;
the [instrumented symbol search](fault-hook-symbols.log) found the expected test
symbols. Neither target is an installed fault API.

## Interruption matrix

The [prior model](../../../docs/spec/snapshot-fault-model-v1.md) and
[ADR 0005](../../../docs/adr/0005-snapshot-fault-injection.md) define the admitted
transitions and oracles. A dedicated child is started with `posix_spawn`; the cut
uses `_Exit(73)` without C++ unwinding. A bounded callback records logical
`NativeFile::write`, `resize` and `sync` events. Each selected event must fire.

| Trace | Before/after boundary events |
| --- | ---: |
| Raw 8 KiB old -> 40 KiB new payload commit | 26 |
| Raw nonempty -> empty payload commit | 28 |
| SQL transaction UPDATE plus INSERT commit | 26 |
| Recovery with committed successor WAL | 16 |
| Recovery with same-generation repair WAL | 10 |
| Recovery with incomplete WAL | 4 |

Commit cases inject returned I/O and synthetic no-space errors or process exits
at each recorded boundary. Recovery cases inject I/O errors and process exits.
Nonempty writes additionally sample deduplicated prefixes `0`, `1`, `n/2`, `n-1`;
16 KiB root writes also use 17 and 45 to cut generation/checksum fields.

Clean reopen must return the complete old or complete new generation and every
payload byte. SQL integration also compares complete expected query results.
Successful controls require the new state. Post-arm returned errors must poison
the live handle and report `indeterminate`; no retry claims a known rollback.
A second clean reopen checks idempotence and WAL retirement. Interrupted recovery
uses separately prepared successor, same-generation and incomplete WAL images.

Native process death leaves the kernel cache operating. These results do not
qualify physical power loss, unordered device persistence, sector tears, a full
filesystem, every possible prefix, internal syscall retries/EINTR, reads, close,
directory-sync or allocation failures. General corrupted-file fuzzing and an
explicit durable/volatile filesystem model remain open. The catalog fuzzer does
not fuzz complete `.gsdb`/WAL files.

## Historical commit-cost benchmark

The two-campaign retention policy removes this older benchmark's outputs from
the current tree. The [original report](https://github.com/gipidevdor/GlifiStore/blob/915e559/engineering/evidence/snapshot-fault-local-2026-11-29/README.md),
[raw observations](https://github.com/gipidevdor/GlifiStore/blob/915e559/engineering/evidence/snapshot-fault-local-2026-11-29/commit-cost.csv)
and [smoke observations](https://github.com/gipidevdor/GlifiStore/blob/915e559/engineering/evidence/snapshot-fault-local-2026-11-29/commit-smoke.csv)
remain in Git history. They describe the recorded historical source and host;
they are not current retained performance measurements. The fault, correctness,
analysis and coverage evidence in this campaign remains retained.

## Reproduction and retained coverage

Reuse one build tree sequentially; switching instrumentation requires
reconfiguration. The complete LLVM toolchain is already installed on this host.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
cmake --preset analyze
cmake --build --preset analyze
CXX=/usr/bin/clang++ scripts/dev.sh verify
CXX=/usr/bin/clang++ scripts/dev.sh races
CXX=/usr/bin/clang++ scripts/dev.sh coverage
GLIFISTORE_FUZZ_CXX=/opt/homebrew/opt/llvm/bin/clang++ scripts/dev.sh fuzz
cmake --fresh --preset release -G Ninja -DCMAKE_CXX_COMPILER=/usr/bin/clang++ \
  -DBUILD_TESTING=OFF -DGLIFISTORE_BENCHMARKS=ON
cmake --build --preset release --target glifistore_commit_benchmark glifistore_assurance
build/glifistore_commit_benchmark --self-test
build/glifistore_commit_benchmark --directory "$HOME/Library/Caches/glifistore-benchmarks" > commit-cost.csv
build/glifistore_assurance . --write-generated
build/glifistore_assurance .
shasum -a 256 -c engineering/evidence/snapshot-fault-local-2026-11-29/SOURCE_SHA256SUMS
```

Selected annotated coverage is retained for the core codec, snapshot, VFS hook,
native VFS and catalog decoder. Core CRC/LE lines were exercised by the foundation
suite; the fault hook's source lines were exercised, but failed assertion
preconditions and impossible enum/default paths were not. The zero-row-width
rejection is unreachable under the current validated schema. Native syscall
failure/retry and directory failure paths remain missed obligations. The negative
snapshot suite and the fault matrix have different scopes; neither is a complete
coverage campaign for all failure paths. Abrupt children bypass normal profile
flushing, so their termination alone does not supply child-side source coverage.
No MC/DC, global percentage or independent qualified verification is claimed.

Only concise logs, annotated source and per-executable summaries are retained.
Raw profiles, growing fuzz corpora and regenerable build objects are removed after
verification. [SHA256SUMS](SHA256SUMS) protects the retained artifact bytes; it is
an integrity inventory, not a correctness proof.

[Cleanup](cleanup.log) removed the owned build and scratch cache, releasing
53,956 KiB (about 52.7 MiB) of measured allocated space while retaining evidence,
active dependencies and concurrent work.
