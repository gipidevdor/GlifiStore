# Paired native TEXT scan control

The probe starts one engine in a fresh process with one worker and an
unindexed in-memory row table. It repeats four independent fixture rows and
checks the expected scalar count during warmup and for every timed query.
Each observation times the public query call and owning result retrieval.
Setup and validation of returned scalars are outside the timed interval.

The cases include five admitted short LIKE patterns across empty, ASCII
anchored, ASCII unanchored and Unicode character shapes. Mixed and long
literal islands and an explicit ESCAPE clause exercise the matching paths
with and without statement-local pattern preparation. The additional column
covers dense three-byte and four-byte scalars, mixed ASCII/two-byte words with
a longer tail scalar, and a long ASCII prefix followed by wider scalars. The direct and computed
counts use an equality predicate with a present or absent bound TEXT value.
The LIKE cases use a computed count to include the ordinary grouping path.

Use native Release build trees for the earlier and candidate source, with
the optional reference package configured. Supply an existing scratch parent
and a new results directory below it.

```sh
sh build.sh "$PRIOR_WORKTREE" "$REFERENCE_PREFIX" "$SCRATCH/prior"
sh build.sh "$CANDIDATE_WORKTREE" "$REFERENCE_PREFIX" "$SCRATCH/candidate"
python3 run.py "$SCRATCH/prior" "$SCRATCH/candidate" "$SCRATCH/accepted"
```

The runner alternates nine serial pairs for one row and for 32,768 rows.
It retains each invocation, expected count, sample timing and Darwin peak
RSS. A sample is the mean of 16,384 one-row queries or eight 32,768-row
queries. Ratios divide the earlier duration by the candidate duration in
each pair. Peak RSS is measured across the full process, including
fixture preparation, and observes both builds with the same linked probe.
