# Native architecture and invariant review

GFS-EVID-NATIVE-ARCHITECTURE-PASS-20261206 records a macOS arm64 iteration
against the published source `45014c6cdfd18e87993ea97e39e6fb58bed54272`.
The [environment record](environment.log) identifies the frozen candidate.

| Boundary | Change and verification |
| --- | --- |
| V3 row-directory append | Compare each copied branch's retained sibling edges with the physical IDs already admitted on the rightmost route. Include a shared full leaf and match IDs regardless of birth. The same fixture fails on the previous planner and passes on the candidate. It checks read count and competing diagnostic order. [Model](../../../docs/spec/models/v3-row-directory-append.md) · [Native regression](append-regression.log) |
| SQL ordering | Use one checked cell comparison for final result ordering and window ranking. The callers retain their own key and row sequencing. A test covers nullable TEXT and DATE keys with consolidated and delta rows, including peer ties and rank gaps. The [focused comparison](order-parity.log) checks order, remaining work budget and diagnostics across 27,744 native cases. [Model](../../../docs/spec/models/sql-ranking-windows.md) |
| Darwin positional I/O | Share the range and progress loop for contiguous reads and writes. The compile-time operation determines mutability, syscall and terminal diagnostics. The [native probe](native-transfer.log) checks the exact request sequence and transferred prefixes on both source revisions. It substitutes short counts, `EINTR`, zero progress and terminal failures in one translation unit. [Model](../../../docs/spec/models/native-io-admission.md) |
| Guides and evidence | Distinguish the SQL catalog from the encoded checkpoint cache and show the available preparation routes. Document how to reconstruct prior review trees in a fresh clone. Both verified tree IDs were recovered from a published ancestor and the recorded patches. [Link and policy checks](documentation.log) · [Pages build](pages.log) · [Fresh reconstruction](fresh-reconstruction.log) |

The append check covers direct sibling edges in copied branches. It reuses the
captured descriptors and adds zero reads. The focused comparisons establish
equal observed behavior for the tested requests and ordering cases.
Throughput, latency, peak RSS and physical durability are outside this run.
The benchmark registry retains its two accepted campaigns.

The [relational integration test](ordering-integration.log) also passes
when the previous executor translation unit is linked with the candidate
test and the same remaining libraries. This exercises the full SQL path
for the new ordering and rank assertions.

## Reconstruct the verified tree

Use the [binary source patch](source.patch.gz) with the published parent and
a fresh alternate index. The [reconstruction result](reconstruction.log)
checks the exact tree ID. The [source digests](SOURCE_SHA256SUMS) cover runtime,
build, test and design inputs. The project record and status follow verification.

```sh
(
    set -eu
    export GIT_INDEX_FILE="$SCRATCH/verification-index"
    git read-tree 45014c6cdfd18e87993ea97e39e6fb58bed54272
    gzip -dc "$EVIDENCE/source.patch.gz" | git apply --cached --whitespace=nowarn
    test "$(git write-tree)" = 6f07057861f9e0a0221112cdea2973647506e67d
)
```

For the [native I/O probe](native-transfer-probe.cpp), compile each variant
with Apple clang and `-std=c++23 -O2 -Wall -Wextra -Wpedantic -Wconversion
-Wshadow -Werror -Iinclude -Isrc -Itests`. To select the prior variant,
export the prior `src/platform/darwin_file.hpp` to an isolated
`platform/darwin_file.hpp` and add its include root first. Use the same probe
source for both binaries. For the instrumented candidate, add
`-fsanitize=address,undefined -fno-omit-frame-pointer`.
The [ordering probe source](order-parity.cpp)
uses the extraction commands in the ordering log. The append regression
builds the same fixture against each `row_append.cpp` with
`-ftrivial-auto-var-init=pattern`, using the source list and flags in its log.

## Native profiles

Configure native Ninja Release and Debug with the available reference
dependency, the [recorded options](native-flags.log) and the pinned formatter.
Run full CTest in Release and with `GLIFISTORE_SANITIZERS=ON`, setting
`ASAN_OPTIONS=halt_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` for the instrumented build.
Run `cmake -DBUILD_DIR=BUILD_DIR -P scripts/verify-install.cmake` against the
Release build.

In another Debug build set `GLIFISTORE_THREAD_SANITIZER=ON`, build
`glifistore_race_checks` and `glifistore_concurrent_writer_fault_tests`
and run serial CTest with `TSAN_OPTIONS=halt_on_error=1`. Select
`-L '^concurrency$'` and then `-R '^concurrent_writer_fault$'`.
Run `scripts/dev.sh analyze`, both pinned formatter modes and
`cmake -P scripts/check-documentation.cmake`. Generate the site in a temporary
copy with `cmake -P scripts/build-pages.cmake`.

The [Release](release-tests.log) and [ASan/UBSan](asan-tests.log) suites
passed 91 tests each. [ThreadSanitizer](races-tests.log) passed 14 entries
and the [writer fault selection](races-writer-tests.log) passed two.
The [analysis profile](analysis.log), [installed consumer](installed-consumer.log),
[formatter](format.log) and [workflow check](workflows.log) passed.
