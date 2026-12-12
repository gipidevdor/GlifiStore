# V3 WAL inspection on Darwin

Native Apple M4, arm64, macOS 27.2.1 (26B131), local APFS and Apple Clang
21.0.0 (clang-2100.4.1.1). The baseline is
`6a4de7fd1b1cd8e6fb3f57aad0b1517dfb8766ca`. Both variants use the same
file owner, native VFS and hardware CRC. The only source substitution
is `src/storage/v3/replay.cpp`.

## Native transfers and outcomes

The probe intercepts the libc calls issued by the V3 storage translation
units and forwards them to Darwin. See the [transfer observations](v3-inspection-io.txt)
and [probe source](v3-inspection-io.cpp). Header and footer are included
in the inspection totals. The later requests are for the one overlay
frame and each apply frame in this fixture.

| Frames | Baseline inspection `pread` | Grouped inspection `pread` | Inspection bytes, both | Whole open `pread`, baseline → grouped |
| --- | ---: | ---: | ---: | ---: |
| 1 | 3 | 3 | 16,568 | 10 → 10 |
| 5 | 7 | 4 | 82,200 | 18 → 15 |
| 9 | 11 | 5 | 147,832 | 26 → 20 |

For full transfers, the calculated inspection budgets for 257 and 1,025
frames are 259 → 67 and 1,027 → 259 requests. The maximum grouped request
is 65,632 bytes. Both implementations issue a WAL `F_FULLFSYNC`, parent
`fsync`, one `pwrite` per data page, two alternating anchor writes and
main `F_FULLFSYNC` calls, and WAL `ftruncate(0)` followed by `F_FULLFSYNC`,
in that order. The probe verifies the exact new checkpoint and retired WAL.

Four injected `EIO` scenarios verify rejection before writes or sync and
compare both files byte for byte. These cover earlier corruption before
later I/O failure, a later single-frame I/O failure, successful individual
reads after a failed group, and a failed final one-frame read. An injected
`EINTR` followed by a positive short transfer reaches the exact target in
the retry control. Both instrumented executables use ASan and UBSan.
The regular storage suites also pass under those sanitizers, including
all 15 original native recovery failure points. [Storage test output](v3-storage-sanitizers.txt).

The grouped path uses the existing Darwin sequential cache behavior.
Apple's `F_RDAHEAD(1)` enables read-ahead and XNU clears `FNORDAHEAD` for
that operation. XNU’s clustered read implementation already tracks
sequential access. `F_RDADVISE` issues advisory prefetch and `F_NOCACHE`
changes data caching. Their effect on cold-cache workloads and on reuse
across inspection, overlay and apply remains unmeasured here. [Apple `fcntl` manual](https://developer.apple.com/library/archive/documentation/System/Conceptual/ManPages_iPhoneOS/man2/fcntl.2.html), [XNU descriptor flags](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/kern/kern_descrip.c), [XNU clustered I/O](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/vfs/vfs_cluster.c).

## Matched timing

Each process reconstructs its WAL before timing `File::open`, then
checks the exact expected file pair outside the timed interval. The
first open for each mode is discarded. Eight alternating process pairs
and three observations per process give 24 matched observations per
size and outcome. Within a pair, match by sample ordinal. Report the
median of the paired baseline-to-candidate ratios along with both raw
medians, range and wins. The series uses freshly written files in the
local filesystem cache. The durable mode includes the real native fences.
See the [raw observations](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/native-darwin-audit-local-2026-11-30/v3-inspection-paired.csv), [summary](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/native-darwin-audit-local-2026-11-30/v3-inspection-summary.txt)
and [timing source](v3-inspection-timing.cpp).

| Frames | Late rejection, paired median | Late rejection wins | Durable open, paired median |
| --- | ---: | ---: | ---: |
| 5 | 1.010× | 14/24 | 1.000× |
| 257 | 1.109× | 20/24 | 0.995× |
| 1,025 | 1.083× | 14/24 | 0.988× |

The 257-frame rejection shows a local improvement. The 1,025-frame
rejection is variable and its individual medians favor the baseline.
The durable control includes synchronization variability and its paired
medians offer no measured speedup. These transfer counts and timings
characterize native calls on this host. Power-loss qualification is open.

## Reproduction

Run from the repository root in Zsh or Bash. The temporary directory is
for source variants, executables and fixtures. Retain the output needed
for the experiment and remove the temporary directory after the run.

```sh
set -eu
v3_evidence=engineering/evidence/native-darwin-audit-local-2026-11-30
v3_scratch=$(mktemp -d /private/tmp/glifistore-v3-observation.XXXXXX)
mkdir "$v3_scratch/data"
git show 6a4de7fd1b1cd8e6fb3f57aad0b1517dfb8766ca:src/storage/v3/replay.cpp > "$v3_scratch/replay-baseline.cpp"
cp tests/v3_storage_tests.cpp "$v3_scratch/fixture.hpp"
common=(-std=c++23 -Wall -Wextra -Wpedantic -Werror -Wconversion
        -Wsign-conversion -Wshadow -Wold-style-cast -Werror=unused-result -Iinclude -Isrc)
sanitized=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all)
overrides=(-Dpread=glifistore_observed_pread -Dpwrite=glifistore_observed_pwrite
           -Dfcntl=glifistore_observed_fcntl -Dfsync=glifistore_observed_fsync
           -Dftruncate=glifistore_observed_ftruncate)
/usr/bin/clang++ "${common[@]}" "${sanitized[@]}" "${overrides[@]}" -c \
  src/storage/v3/file.cpp -o "$v3_scratch/file.o"
/usr/bin/clang++ "${common[@]}" "${sanitized[@]}" -c \
  "-I$v3_scratch" "$v3_evidence/v3-inspection-io.cpp" -o "$v3_scratch/probe.o"
for variant in baseline candidate; do
  replay=src/storage/v3/replay.cpp
  if [[ "$variant" == baseline ]]; then replay="$v3_scratch/replay-baseline.cpp"; fi
  /usr/bin/clang++ "${common[@]}" -O3 -DNDEBUG "$v3_evidence/v3-inspection-timing.cpp" \
    src/storage/v3/{file,wire}.cpp "$replay" src/platform/snapshot_checksum.cpp \
    -o "$v3_scratch/timing-$variant"
  /usr/bin/clang++ "${common[@]}" "${sanitized[@]}" "${overrides[@]}" -c \
    "$replay" -o "$v3_scratch/replay.o"
  /usr/bin/clang++ "${common[@]}" "${sanitized[@]}" "$v3_scratch/"{file,probe,replay}.o \
    src/storage/v3/wire.cpp src/platform/snapshot_checksum.cpp -o "$v3_scratch/io-$variant"
  GLIFISTORE_TEST_DIRECTORY="$v3_scratch/data" "$v3_scratch/io-$variant" "$variant"
done
python3 - "$v3_scratch" <<'PY'
from pathlib import Path
import subprocess
import sys

scratch = Path(sys.argv[1])
print('variant,pair,frames,mode,sample,nanoseconds')
for pair in range(1, 9):
    sizes = (5, 257, 1025) if pair % 2 else (1025, 257, 5)
    variants = ('baseline', 'candidate') if pair % 2 else ('candidate', 'baseline')
    for size in sizes:
        for variant in variants:
            output = subprocess.check_output(
                [scratch / f'timing-{variant}', scratch / 'data', str(size), '3'], text=True
            )
            for row in output.splitlines():
                print(f'{variant},{pair},{row}')
PY
```
