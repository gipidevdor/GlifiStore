# Matched in-memory predicate comparison

Build the probe twice against the prior and candidate native Release
archives. Set `SOURCE` and `BUILD` to the corresponding source and build
directories. Set `PROBE` to this directory and `BINARY` to the intended
temporary executable. The reference variables supply the existing comparator
source, the external reference library and its ABI headers.

```sh
xcrun clang++ -O3 -DNDEBUG -std=c++23 -I"$SOURCE/include" -I"$SOURCE/src" \
    -isystem "$REFERENCE_INCLUDE" \
    "-DGLIFISTORE_REFERENCE_HARNESS=\"$REFERENCE_HARNESS\"" "$PROBE/predicate-compare.cpp" \
    "$BUILD/libglifistore_engine.a" "$BUILD/libglifistore_grammar.a" \
    "$BUILD/libglifistore_storage.a" "$BUILD/libglifistore_foundation.a" \
    "$REFERENCE_LIBRARY" -framework CoreFoundation -o "$BINARY"
python3 "$PROBE/run-predicate-compare.py" "$PRIOR_BINARY" "$CANDIDATE_BINARY" "$NEW_OUTPUT_DIRECTORY"
```

The runner uses serial process triples and alternates their order. The
candidate executable supplies the reference-only processes. All databases
are in memory, GlifiStore uses one participant, and each variant seeds its
own table with the same deterministic values. Seeding and three warmup
queries occur before the five recorded queries in each process. The C++ and
Python oracles verify the exact count for every process, including NULLs.

Tuple comparisons execute the same SQL in both engines. The prefix pattern
uses eight case-sensitive GLOB predicates joined by OR in the reference.
The repeated lowercase pattern checks a trailing exclamation point, a
nonempty prefix and absence of nonlowercase ASCII characters. The OVERLAPS
fixture uses DATE on GlifiStore and day offsets from the same epoch on the
reference. A CASE expression normalizes reversed or missing endpoints and
decides overlap on the same half-open window. These comparisons apply to
the admitted fixtures and predicate semantics.

Native timings include the full warmed query call. Reference fresh
timings include preparation and finalization. Reference reused timings
include binding and reset of a statement prepared outside the interval.
The order of fresh and reused timings alternates. The report gives medians
of process medians and whole-process peak resident bytes, which include
seeding, warmup and result validation. The measured intervals are in memory.
