# Direct-column DISTINCT observations

The probe links the same input and result oracle against the prior and
candidate native Release archives. Every invocation seeds an in-memory table,
checks two warm queries, then records seven query intervals. Each result
agrees with the expected column labels, row count, order, BIGINT key and full
binary TEXT or packed BIGINT value. Seven process pairs per fixture alternate
which build runs first. The summary uses a median across the within-process
medians. Result validation is outside the query interval.

Repeated fixtures have at most 32 distinct keys and a heap-backed TEXT value
with an embedded NUL. The high-cardinality control has one unique tuple per
input row. The packed control has repeated BIGINT input and uses the ordinary
candidate path. The probe records `ru_maxrss` at seeding and after all queries
in each process. The high-water mark includes the database, warm queries,
result and verification allocations. The candidate builds include the
iteration's transaction and decoder changes, so whole-process peak differences
cannot isolate DISTINCT allocations.

To reproduce, compile the probe twice against the native Release archives.

```sh
xcrun clang++ -O3 -DNDEBUG -std=c++23 -I include distinct-probe.cpp \
    "$BUILD/libglifistore_engine.a" "$BUILD/libglifistore_grammar.a" \
    "$BUILD/libglifistore_storage.a" "$BUILD/libglifistore_foundation.a" \
    -framework CoreFoundation -o "$BINARY"
python3 run-distinct.py "$PRIOR_BINARY" "$CANDIDATE_BINARY" "$NEW_OUTPUT_DIRECTORY"
```
