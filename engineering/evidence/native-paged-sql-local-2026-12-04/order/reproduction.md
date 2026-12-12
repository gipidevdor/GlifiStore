# Filtered BIGINT ordering window witness

Build the prior source and candidate as native Release builds with compile
commands exported and the optional reference comparison target enabled.
Use the same compiler, SDK and linked package for each build. Set `BASELINE`
and `CANDIDATE` to the respective build directories, `PROBE` to this source
directory and `WORK` to a new scratch directory.

```sh
python3 engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py \
  "$BASELINE" "$PROBE/filtered-order.cpp" "$WORK/baseline"
python3 engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py \
  "$CANDIDATE" "$PROBE/filtered-order.cpp" "$WORK/candidate"
python3 "$PROBE/run-order.py" "$WORK/baseline" "$WORK/candidate" "$WORK/results"
```

The two direct BIGINT columns, value generator and 16-row ordering window
match the previously retained unindexed top-16 fixture. This probe uses only
that table in memory and one worker. Schema creation and input generation,
insertion, a warm invocation and checked validation run outside the query
timer. Every invocation returns owning rows. The expected rows follow by
descending score and ascending IDs through each score's arithmetic
progression, restricted by the fixture's known ID interval and maximum score.
Exact column labels, row shape and typed values are checked before the result
digest is published. Both executables must expose the qualified native sort
witness.

The 32-row literal TRUE case remains below the candidate admission threshold.
Literal TRUE cases at 1,000 and 100,000 rows cross it. At 100,000 rows, a bound
BIGINT score predicate admits approximately half of the rows and a bound ID
predicate retains the final 32 rows. An unfiltered window and a compound
`TRUE AND TRUE` predicate exercise the existing compact and ordinary routes.
Nine pairs alternate process order separately for each case. Measured query
time includes public entry, native binding, predicate evaluation, ordering,
and owning output. Darwin RSS is a whole-process high-water mark, including
fixture generation and common linked probe code.
