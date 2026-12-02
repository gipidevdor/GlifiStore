# Native independent pager allocation bounds

The paired control is the actual pre-turn checkout. Both variants compile the
recorded pager translation unit and use the same native checksum and Foundation
libraries. The test-specific fixture injects only admitted allocation maps.
Sparse record extents keep setup and disk space bounded. The public probe checks
the lowest allocated ID, zeroing and both complete metadata slots after mutation.
The full control checks the exact limit diagnostic. Fault tests separately check
the writes before and after the first slot and reopen with the selected generation.

Seven native Release pairs per workload are run in shuffled case order with
alternating control/candidate order. The exact counts and digests agreed in all
91 pairs. Retained values are medians, including the median of per-pair ratios.

| Kernel and shape | Control | Candidate |
| --- | ---: | ---: |
| Select, tiny | 3.35 ns | 4.62 ns |
| Select, early hole | 3.06 ns | 4.35 ns |
| Select, fragmented, first hole near 32,768 | 1,257 ns | 23.9 ns |
| Select, dense prefix, first hole near 65,520 | 2,487 ns | 28.8 ns |
| Select and prepare a canonical next slot, tiny | 1,269 ns | 1,247 ns |
| Select and prepare, fragmented | 2,861 ns | 1,458 ns |
| Select and prepare, late | 4,061 ns | 1,465 ns |

Public allocation plus deallocation medians ranged between 16 and 18 ms on
both builds. The median paired ratios across those cases ranged from 0.973 to
1.039. The full rejection median was 44 ns on the control and 52 ns on the
candidate. The file-backed samples include the original native sync requests
and do not support a durable throughput claim. The 16-byte process-local
summary avoids rescanning allocated bitmap prefixes. The staged byte update
and shared zero page remove the per-allocation bitmap and payload heap
allocations. No process-RSS difference is inferred from this probe.

## Reproduction

Set CONTROL_TREE to the pre-turn source, CANDIDATE_TREE to the tested source
and CONTROL_BUILD to a native Release build of the control. Use an existing
private directory for WORK and set EVIDENCE to this directory.

Install and select the pinned formatter, then build glifistore_storage using
the normal CMake Release configuration. From the repository root, compile both
probes with the same libraries and native flags.

~~~sh
link_probe() {
    tree=$1
    binary=$2
    shift 2
    xcrun clang++ -O3 -DNDEBUG -std=c++23 -arch arm64 \
        -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow \
        -Wold-style-cast -Werror=unused-result \
        -I"$tree/include" -I"$tree/src" "$@" \
        "$EVIDENCE/probe.cpp" "$CONTROL_BUILD/libglifistore_storage.a" \
        "$CONTROL_BUILD/libglifistore_foundation.a" -o "$binary"
}
link_probe "$CONTROL_TREE" "$WORK/control"
link_probe "$CANDIDATE_TREE" "$WORK/candidate" -DGLIFISTORE_PAGER_SUMMARY=1
python3 "$EVIDENCE/run.py" "$WORK/control" "$WORK/candidate" "$WORK/pager-paired.csv"
~~~

The macro selects the probe's internal reference or candidate staging call.
It does not modify production sources or flags.

[Raw pairs](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/pager/pager-paired.csv) · [Medians](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/pager/summary.csv) ·
[Source digests](source-sha256.txt) · [Environment](environment.txt)
