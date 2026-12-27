# Native robustness review

Native macOS 27.2.1 (26B131), arm64 Apple M4, Apple Clang 21.0.0,
SDK 27.2 and C++23. An isolated worktree included the active source changes.
Local Finder metadata and duplicate editor files outside the project build were
preserved in the active checkout.

The [file inventory](inventory.tsv) records the reviewed source snapshot and its
file categories. The [inventory results](inventory.log) list the actual parser
and SPDX checks. The native profiles exercise the executable, installed public
headers, tests and selected analyzers. Historical evidence and upstream files
are inventoried separately, with syntax checks where their formats apply.
[Native file coverage](native-file-checks.log) lists the compilation witnesses
for 114 translation units and 77 headers. The [retention check](retention-check.log)
verifies both registered benchmark campaigns against their recorded digests.

| Boundary | Refinement and witnesses |
| --- | --- |
| Unsigned arithmetic | Compile-time admission and exact overflow checks for four integer widths, including all 65,536 pairs of byte values against a wider oracle. The rejection diagnostic owns its text. |
| Buffer pool | Moved-from owners report closure. Native tests exercise shared copies, retained pins and release of the final lock. |
| Native file open | Existing handles are checked for a regular file before adoption. Tests cover two open routes, rejected native objects, same-owner retry and checked symlink policy. |
| SQL INSERT and parse caching | Staging caps retained TEXT and checks the decisive row before rejection. Syntax retention is restricted to ASCII on promotion. Tests cover rollback, mixed layouts, competing diagnostics and a thread-locale change. |
| Assurance tool | Resolved references stay in the repository. Status generation stages complete bytes before replacement, with rejected-path, cleanup and hard-link tests. |
| CLI output | The process dispatches a later command only after checking completed stdout output. A native pipeline test verifies the checked diagnostic, rollback and committed rows after reopening. |

The operating models identify guards, ownership, work limits and residual
assumptions. In particular, assurance checks use a stable repository namespace
and the native storage checks apply to the admitted macOS configuration.
The offline importer can reach bounded private staging before rejecting certain
invalid destination or limits arguments. Moving that validation ahead of source
preparation would change the order of diagnostics. Complete semantic proof and
platform durability qualification have separate obligations.

[Release](release-tests.log) · [ASan and UBSan](verify-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Installed consumer](verify-consumer.log) ·
[SQL fuzz profile](fuzz-sql_frontend.log) ·
[catalog fuzz profile](fuzz-catalog_decoder.log) ·
[snapshot fuzz profile](fuzz-snapshot_file.log) ·
[Clang-Tidy](analyze-build.log) and [tool version](analyze-tool-version.log) ·
[Native source manifest](SOURCE_SHA256SUMS)

Use the [Release configure command](configure-release.command) with an absolute
`BUILD` path. Run native CTest and the checked project profiles from the
verified checkout. The fuzzer profile records its seed and budgets in the logs.
The Release results come from a clean rebuild after a stale object was
identified in an earlier incremental build.

```sh
cmake --build "$BUILD" --parallel 6
ctest --test-dir "$BUILD" --output-on-failure --parallel 5
scripts/dev.sh verify
scripts/dev.sh races
GLIFISTORE_FUZZ_CXX=/opt/homebrew/opt/llvm/bin/clang++ scripts/dev.sh fuzz
CXX=/usr/bin/clang++ scripts/dev.sh analyze
```

## SQL integration

The later snapshot adds row predicates, `SIMILAR TO` and `OVERLAPS`. The bound
tuple test passes its typed arguments as a span. The exhaustive overlap test
projects the key it orders by and verifies all 256 endpoint combinations.
The [integration manifest](INTEGRATION_SOURCE_SHA256SUMS) supersedes the
matching entries in the initial source manifest and adds four models.
The [integrated Release suite](integration-tests.log) passed all 80 tests.
The [integrated ASan/UBSan run](integration-sanitizers-tests.log) passed
the parser and engine tests and their mandatory formatting check.

```sh
cmake --preset sanitizers
cmake --build build --parallel 5 --target glifistore_engine_tests glifistore_sql_tests
ctest --test-dir build --output-on-failure --parallel 3 -R '^(engine|sql)$'
```
