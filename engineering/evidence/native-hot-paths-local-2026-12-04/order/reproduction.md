# Compact BIGINT ordering window witness

Build the prior source and candidate as native Release builds with compile
commands exported and the optional reference comparison target enabled.
Use the same compiler, SDK and linked package for each build. Set `BASELINE`
and `CANDIDATE` to the respective build directories, `PROBE` to this source
directory and `WORK` to a new scratch directory.

```sh
python3 engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py \
  "$BASELINE" "$PROBE/compact-order.cpp" "$WORK/baseline"
python3 engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py \
  "$CANDIDATE" "$PROBE/compact-order.cpp" "$WORK/candidate"
python3 "$PROBE/run-order.py" "$WORK/baseline" "$WORK/candidate" "$WORK/results"
```

The two direct BIGINT columns, value generator and 16-row ordering window
match the previously retained unindexed top-16 fixture. This probe uses only
that table in memory and one worker. Schema creation and input generation,
insertion, a warm invocation and checked validation run outside the query
timer. Every invocation returns owning rows. The expected rows follow by
descending score and ascending IDs through each score's arithmetic
progression. Exact column labels, row shape and typed values are checked
before the result digest is published. Both executables must expose the
qualified native sort witness.

The 32-row case remains below the candidate admission threshold. The 1,000-row
and 100,000-row direct cases cross it. A 100,000-row query with a constant TRUE
predicate has identical results and takes the ordinary predicate-bearing route.
Nine pairs alternate process order separately for each case. Measured query
time includes public entry, native binding, ordering and owning result.
Darwin RSS is a whole-process high-water mark, including fixture generation
and common linked probe code, rather than the allocation size of the query.
