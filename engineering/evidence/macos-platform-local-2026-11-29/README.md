# macOS-first native platform boundary verification

Starting revision: `9db2024ff2fc7651563732e1031409fc903f2e4d`, with prior uncommitted
SQL, CLI, catalog, pager and snapshot-fault work preserved. The
[source inventory](SOURCE_SHA256SUMS) identifies actual implementation/test/build
inputs. Inventories before and after the campaigns matched. This identifies a
working tree, not a new commit or a reproducible-build claim.
[Environment](environment.log): macOS 27.2.1 (26B131) arm64, Apple M4, Apple Clang
21.0.0, SDK 27.2, C++23, CMake 4.5.0, Ninja 1.13.2, LLVM 23 clang-tidy and
clang-format 21.1.8. All milestone/release gates remain open.

## Contract and implementation

[ADR 0007](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0007-macos-first-platform-boundary.md) and the
[prior model](../../../docs/spec/models/platform-boundary.md) define target
admission, native ownership and the lexical dependency boundary. macOS is the
current optimization/verification priority. Native headers and owning POSIX or
Windows file implementations are private under `src/platform/`; the common VFS
owns the selected backend by value. macOS/Linux share the existing POSIX code.
Current syscall arguments, retry loops, errors, synchronization order and wire
bytes were preserved. No accelerated CRC, SIMD, CPU dispatch or stronger sync was
introduced. Source selection is separate from OS/ISA/filesystem qualification.

## Observed results

- [ASan/UBSan](asan-tests.log): 25/25 tests passed, including VFS, native target
  admission, the 508-case fault matrix, byte-format/CRC checks and SQL/pager suites.
  [Build](asan-build.log) passed fatal warnings, 16 independent public headers and
  the expanded 41-source policy scan. The
  [installed-package consumer](install-consumer.log) passed with only the public API.
- [VFS/fault trace](asan-trace.log): exclusive ownership/release, nonzero-offset
  byte transfers, incomplete reads with untouched tails, resize, empty transfers
  and native sync return values passed. Fault cases remain 294 returned errors +
  214 process cuts, including 208 sampled prefixes. Successful commit trace counts
  remain 26/28/26 and recovery traces 16/10/4. Exact old/new generation/payload and
  SQL oracles, poisoning and reopen idempotence passed.
- [TSan](tsan-tests.log): all four concurrency checks passed separately.
- [Static analysis](analyze-build.log): the scoped build passed across 12 ordinary
  production and four instrumented translation units with the private selected
  backend. [Tool version](analyze-tool-version.log) is recorded.
- [Coverage](coverage-report.log): 25 tests passed and 18 per-executable reports
  were produced without merge/export/report diagnostics. No aggregate coverage
  percentage or MC/DC claim is inferred.
- [Formatting](format.log): pinned write/check passed for 56 native source files.
  [Final checks](final-checks.log) record source hashes, metadata and diff checks.

[Configuration](asan-configure.log) reports the actual macOS/arm64/POSIX target and
a passing compiler/target probe. CTest also requires unsupported and cross-build
configurations to reject at the intended early guards. The individual diagnostic
captures are [unsupported target](unsupported-target.log) and
[cross-compilation](cross-build-rejected.log); these are expected negative checks,
not failed native builds. Other Apple OS families are excluded by the source
selector and have not been executed in this campaign.

The policy tool's positive/negative fixtures cover retained include operands,
native header/macro/API spellings, normalized backend paths, the exact common-VFS
selector exception, comments/literals and nonliteral includes. Tests/host tools
are outside the portable `include/` + `src/` dependency rule. The guard is lexical:
unknown APIs, macro aliases, transitive dependencies and semantic equivalence
remain review obligations.

The [link command](fault-link-command.log) keeps ordinary and instrumented engine
definitions separate. The [ordinary symbol search](normal-hook-symbols.log) found
no fault observer/TLS symbols; the [instrumented search](fault-hook-symbols.log)
found the expected test symbols. Private platform headers are not installed.

## Optimized code inspection and coverage limits

The independent [C++23 size witness](optimized-size-probe.cpp), compiled with native
Clang `-O3`, produced [this assembly](optimized-size-probe.s). Its entry point tail
branches directly to the concrete POSIX size implementation, which calls `fstat`;
there is no virtual or runtime-OS dispatch in that witness. Static assertions also
check the ordinary facade/backend size, alignment and nonpolymorphic/noncopyable/
nonmovable ownership. This is one code-generation observation, not a latency
benchmark or a claim that every forwarding function is inlined. Native errors
can still allocate diagnostic strings; whole database operations are not claimed
allocation-free or lock-free.

Annotated reports retain [POSIX](coverage/coverage-vfs-posix.txt),
[ordinary facade](coverage/coverage-vfs-facade.txt),
[fault facade](coverage/coverage-fault-facade.txt) and
[policy tooling](coverage/coverage-source-policy.txt) coverage. Native write/resize/
sync failure forwarding, syscall retries/EINTR, negative native sizes, some lock/
directory errors and exhaustive source-reader failures remain missed obligations.
Logical observer faults do not themselves cover backend syscall failure branches.
Abrupt children bypass normal profile flushing; a termination does not establish
child-side source coverage. Windows code is not compiled/executed by this Mac run.

SQL/catalog fuzzing was not repeated: those sources and inputs are unchanged from
the [prior campaign](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/snapshot-fault-local-2026-11-29/README.md). The changed source
policy tokenizer instead has dedicated positive/negative fixtures under sanitizers
and inspected coverage. No new performance result is claimed for this extraction.

## Reproduction and residual obligations

Use one build tree sequentially:

```sh
scripts/dev.sh format
scripts/dev.sh format-check
CXX=/usr/bin/clang++ scripts/dev.sh verify
CXX=/usr/bin/clang++ scripts/dev.sh analyze
CXX=/usr/bin/clang++ scripts/dev.sh races
CXX=/usr/bin/clang++ scripts/dev.sh coverage
cmake -DROOT="$PWD" -P cmake/CheckPlatformAdmission.cmake
/usr/bin/clang++ -std=c++23 -O3 -Iinclude -Isrc -S \
  engineering/evidence/macos-platform-local-2026-11-29/optimized-size-probe.cpp \
  -o optimized-size-probe.s
shasum -a 256 -c engineering/evidence/macos-platform-local-2026-11-29/SOURCE_SHA256SUMS
```

Linux, Windows, macOS x86_64, cross-ISA/universal generators and runtime slices,
host-tool bootstrap for cross-compilation, feature-safe accelerated kernels and
filesystem/device durability require their own contracts and native campaigns.
Native process death still preserves the kernel cache; physical power loss and a
full filesystem remain unqualified. The retained summaries are per executable and
must not be summed. Raw profiles and the owned build/cache are regenerable;
retained artifacts are protected by [SHA256SUMS](SHA256SUMS), while
[CONTRACT_SHA256SUMS](CONTRACT_SHA256SUMS) identifies the final specifications and
traceability. Checksums are integrity inventories, not correctness proofs.

[Cleanup](cleanup.log) removed the owned build and scratch cache, releasing
119,616 KiB (about 116.8 MiB) of measured allocated space. Prior evidence, active
dependencies, deliverables and concurrent work were preserved.
