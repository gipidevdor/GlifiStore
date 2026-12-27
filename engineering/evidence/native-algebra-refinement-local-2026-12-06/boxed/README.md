# Boxed block detachment control

Apple M4, arm64, native Apple Clang and Release flags. The two builds
reuse the native composite TEXT fixture generator and change the
`DeltaRows` header. The prior header is from
`6b1420cd3731fa40292ab30163103155dc92fd9e`.
The physical fixture has 100,000 rows, two short TEXT columns and one
BIGINT. Every iteration stages one deletion at logical ordinal 33,333
with the predecessor pinned, then verifies the adjacent survivors and
the preserved predecessor. The timed interval encloses only
`DeltaRows::erase_one`. Query binding and commit belong to the separate
native SQL workload. The contention-free fixture repeatedly touches the
same block and uses comparison only within these warm intervals.

Each process performs 128 warmup calls and measures 2,048 calls.
The harness alternates AB/BA process order for 15 pairs. Median per-process
medians were 1,084 ns prior and 667 ns current. The median paired ratio
was 0.61588, with pairs between 0.59289 and 0.66700.

From the candidate checkout, use a scratch directory with these probe files.

```sh
mkdir -p "$WORK/prior/core"
git show 6b1420c:src/core/delta_rows.hpp > "$WORK/prior/core/delta_rows.hpp"
python3 "$WORK/run.py" "$PWD" "$WORK"
```

[Build commands](commands.json) and [raw observations](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/native-algebra-refinement-local-2026-12-06/archive.md#boxed-observations-jsonl-gz)
describe the recorded run. [Source digests](source.sha256) identify the inputs.
