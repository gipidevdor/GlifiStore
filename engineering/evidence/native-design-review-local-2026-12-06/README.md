# Native design review and repository cleanup

GFS-EVID-NATIVE-DESIGN-REVIEW-20261206 records a macOS arm64 iteration. The
[environment record](environment.log) identifies the verified source and its
parent. The parent is the source from the
[preceding cleanup](../native-quality-cleanup-local-2026-12-06/README.md).

| Boundary | Change | Witness |
| --- | --- | --- |
| V3 BIGINT index insertion | After reading the route, compare the copied ancestors' retained direct edges against the physical IDs of displaced pages. Preserve the routed read error and reject aliases before checking the key and available reservations. | The [index test](../../../tests/paged_primary_index_tests.cpp) exercises both equal and different births, the positive case, competing errors and the number of reads. [Native regression](focused-checks.log) |
| Pratt expression parser | Use a syntactic family for dispatch. Advance past the suffix of a compound predicate once bounded lookahead admits it. | The same extended [SQL suite](../../../tests/sql_tests.cpp) passes with the preceding parser and the candidate. It covers AST shape, precedence, parameter positions and exact errors for incomplete prefixes. [Focused checks](focused-checks.log) |
| CLI terminal output | Stage complete escapes and short runs in a 1 KiB buffer. Borrow a wholly printable span or a long valid run. | A [PTY fixture](../../../cmake/CheckCliSession.cmake) checks multiple chunks, a long printable run and a multibyte control. The [native stream probe](terminal-writes.log) compares both implementations against the exact byte oracle. |
| Documentation | Index the ADRs by topic. Reconcile the guides with the native formatter gate, current CI profiles, Pages staging, incremental writes and commit outcomes. | [ADR index](../../../docs/adr/README.md), [policy and links](documentation.log), [generated site](pages.log). |

The CLI witness uses a counting stream buffer. For 4,096 alternating
printable bytes and tabs, the same 20,480 rendered bytes require 8,192
nonempty stream insertions before the change and 21 after it. Printable
and redirected controls each use one insertion in both variants. These
are stream operation counts. Kernel writes, latency and RSS are outside
the measurement. The benchmark registry still covers the two previously
accepted campaigns.

The [parser differential](parser-differential.log) compares 1,150 queries
through two CLI binaries linked with the preceding and candidate parsers.
The [compressed input](parser-corpus.sql.gz) includes successful and rejected
statements. After removing the two license header lines, submit the same
bytes to both CLIs and compare stdout, stderr and the exit status.

The refinements are specified in the [index insertion model](../../../docs/spec/models/v3-primary-index-insert.md),
[parser token model](../../../docs/spec/models/parser-token-text.md) and
[CLI model](../../../docs/spec/models/cli-session.md). The insertion witness
covers direct edges copied by this mutation. It uses only the routed pages
and retains the existing v3 file and publication contracts.

## Reconstruct the verified tree

The [binary patch](source.patch.gz) reproduces the tree from its recorded
parent. Use a fresh alternate index and verify `git write-tree` against
the [reconstruction result](reconstruction.log). The
[source digests](SOURCE_SHA256SUMS) cover runtime, build, test and design
inputs in that snapshot. The final CLI model clarifies the stream error
boundary after the snapshot. Its delivered digest is recorded with the
[documentation checks](documentation.log). Generated status and this record
also follow the verification.

```sh
export GIT_INDEX_FILE=SCRATCH/reconstruction-index
git read-tree ac628891894f69e5e4108436b67d50991424b866
gzip -dc EVIDENCE/source.patch.gz | git apply --cached --whitespace=nowarn
git write-tree
unset GIT_INDEX_FILE
```

For the focused stream comparison, use the same
[probe source](terminal-write-count.cpp) with each source revision. Extract
the definitions of `utf8_width` and `write_text` from `cli/main.cpp` into a
private `terminal-render.inc`. Build the probe with
`clang++ -std=c++23 -O2 -Wall -Wextra -Werror -IINC_DIR` and run each
binary. The probe checks the complete output of every case before printing
input, output and stream operation counts.

## Native profiles

Configure native Ninja Release and Debug with the available reference
dependency, using the [recorded options](native-flags.log) and the pinned
formatter. Run the full CTest suite in Release and with
`GLIFISTORE_SANITIZERS=ON`, setting `ASAN_OPTIONS=halt_on_error=1`
and `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` for the
instrumented run. Run `cmake -DBUILD_DIR=BUILD_DIR -P scripts/verify-install.cmake`
against the Release build.

In another Debug build set `GLIFISTORE_THREAD_SANITIZER=ON`, build
`glifistore_race_checks` and `glifistore_concurrent_writer_fault_tests`
and run serial CTest with `TSAN_OPTIONS=halt_on_error=1`. Select
`-L '^concurrency$'` and then `-R '^concurrent_writer_fault$'`.
Run `scripts/dev.sh analyze` separately with the documented native compiler
and clang-tidy. Run both pinned formatter modes and
`cmake -P scripts/check-documentation.cmake`. Generate the site in a temporary
copy with `cmake -P scripts/build-pages.cmake`.

The [Release](release-tests.log) and [ASan/UBSan](asan-tests.log) profiles
passed 91 tests each. [ThreadSanitizer](races-tests.log) passed 14 entries
and the [writer fault selection](races-writer-tests.log) passed two.
The [analysis profile](analysis.log), [installed consumer](installed-consumer.log),
[formatter](format.log) and [workflow check](workflows.log) passed.
