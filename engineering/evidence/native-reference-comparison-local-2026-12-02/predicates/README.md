# Paired character predicates and filtered counts

The probe compares the public GlifiStore query call with the independent
reference in two modes. All three receive the same SQL, a fixed TEXT
parameter for each workload, and the same deterministic in-memory fixture.
The reference's `prepare` mode prepares, binds, steps and finalizes each
invocation. The `reuse` mode prepares and binds once outside timing, then
resets and steps the same statement. It retains the same parameter value.
GlifiStore uses its warm public API and one worker. The reference checks
`threads=0`, runs one connection on the caller thread and checks the requested
case-sensitive LIKE setting with actual predicates.

The fixture repeats four independently classified row types. It has no
index, four non-null columns and ordinary row placement where supported.
All setup and one warm invocation run outside the interval. The tests cover
empty, anchored and substring ASCII patterns, a Unicode prefix, Unicode
underscore width, direct COUNT of all matches or a nonnullable BIGINT, a
no-match count, and a computed count control. The LIKE queries use
`COUNT(*) + 0` to keep the tested matcher separate from direct
cardinality-only aggregation. The fixture establishes Unicode scalar width
and case behavior on this admitted subset. The input is valid UTF-8 TEXT.

The elapsed interval includes SQL execution, typed scalar retrieval and
storing the scalar for each invocation. The native API produces an owning
result and the reference uses its scalar C API. Admission and result shapes
are checked during execution. After timing, every scalar is checked against
the independent fixture oracle. The run emits no timing for a failed
invocation. The reuse diagnostic counts automatic statement repreparations
including the warm invocation.

Use a native Release build of the declared revision and the pinned formatter.
The independent reference prefix must contain development headers and a native
shared library. From this evidence directory:

```sh
sh build.sh "$WORKTREE" "$REFERENCE_PREFIX" "$SCRATCH/predicate-compare"
python3 run-pairs.py "$SCRATCH/predicate-compare" "$SCRATCH/predicates"
```

The runner admits one through nine sets and runs them serially. Nine sets
balance the three backend modes across invocation order. Each process
loads a fresh table. One-row cases use 16,384 timed queries per process and
32,768-row cases use eight. The ratios use reference time divided by native
time for exact paired cases. Peak RSS is one high-water mark per process
including setup, all query cases and the common probe image linked to the
reference. It is not a count-specific memory figure. These observations
apply to the retained host and fixtures.
