# Native delta directory verification

The directory owns the logical row count for its generation. On a
shared point update, the owner detaches the root and at most one section,
one group and one cell block. Section and group edit permissions are
fixed-width bitmaps. Unchanged owners and row addresses remain shared.

## Requested allocation volume

Apple M4, macOS 27.2.1 (26B131), Apple Clang 21.0.0, SDK 27.2 and C++23.
The flat and sectioned header SHA-256 digests are
`58ebc5999e9fede7ee2180775935a55347c8f769f31b10ede84d75929750da9e`
and `099acb8a40d21558beffd0231606202cf147ac5b3a68df591c06c54df99ed785`.
Both headers support compact BIGINT cells. Comparing the same cell form
isolates the effect of the directory.

Each of 54 alternating native process pairs held a seed and 256 edited
generations. The probe counted allocation requests only during the copy
and edit loop, before checking historical cells, untouched block identity,
append at the section boundary and lookup digests. Measurements are
requested allocator bytes and exclude allocator bookkeeping.

| Fixture | Metadata and owner bytes per edit | Total bytes with Value cells | Total bytes with compact BIGINT cells |
| --- | ---: | ---: | ---: |
| 7,750 rows × 129 columns | 3,856 → 1,224 | 12,112 → 9,480 | 5,920 → 3,288 |
| 100,000 rows × 1 column | 2,104 → 1,008 | 4,152 → 3,056 | 2,616 → 1,520 |
| 31 rows × 1 column | 952 → 864 | 3,000 → 2,912 | 1,464 → 1,376 |

All unmodified generation copies allocated zero additional storage.
Each edit made six requests instead of five. Matched edit latency fell
24–49% on the wide and narrow fixtures and rose 2–9% on the small fixture.
Sequential cell lookup took 8–23% longer in the paired microbenchmarks.
Random cell lookup ranged from 3% faster to 22% slower. The timings are
local pointer and cell measurements on this host.

Compile the [directory probe](directory-probe.cpp) with
`xcrun clang++ -std=c++23 -O3 -DNDEBUG -Isrc -Iinclude` against each header.
Define `GLIFISTORE_TYPED_DELTA_PROBE` for compact BIGINT mode. Invoke the
result with `wide 256`, `narrow 256` or `small 256` in a fresh process.

## Correctness witnesses

The catalog test exercises shared reads, two generations of point edits,
a frozen partial tail extending across a section boundary and subsequent
edits in both sections. Whole-engine tests exercise snapshot isolation,
catalog encoding, file reopen and the existing persistence fault campaign.

The [allocation failure witness](allocation-failures.cpp) fails each
allocation in turn for a shared edit and for appends across a section
boundary in shared and private owners. Each rejection preserves logical
count, original cell addresses and detached inputs. Compile with
`xcrun clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Isrc -Iinclude`.

The [failure log](allocation-failures.log) records all 29 rejection positions.
The integrated compact BIGINT source was verified in a detached worktree
created from `95a3ac0f411a7e98f1c126982a23f8b9feb0c821`.
`scripts/dev.sh format` and `scripts/dev.sh format-check` used clang-format
21.1.8. `scripts/dev.sh verify` passed [64 ASan/UBSan tests](asan-ubsan.log)
and the [installed consumer](installed-consumer.log).
`scripts/dev.sh races` passed [11 ThreadSanitizer tests](tsan.log).
