# SIMILAR TO execution controls

The prior and candidate executables issue the same parameterized COUNT
statement against the same source-order fixture. The engine is configured
for one worker. The oracle counts the admitted suffix independently and
checks the result column, type and value after warmup and every interval.
The timed interval includes the public query call and result ownership.

The ASCII wide population exercises many active positions with few
accepting follow edges. The repeated chain, Unicode and character range
populations control for short frontiers, wide UTF-8 bytes and the scalar
enumeration route. Each process warms three invocations and reports seven
observations. The runner alternates fresh-process variant order across
seven pairs per population. Summaries take the median across process
medians. Whole-process peak includes startup, input preparation and
fixture validation.

These are integrated before-and-after observations. The candidate selects its
residual matcher once per scan and uses the ASCII literal index on admitted
automaton transitions. The samples capture their combined effect.

## Reproduction

Build both frozen sources as native Release. Compile the same probe twice
with each build's include directory and native archives. Set SOURCE, BUILD
and BINARY to their corresponding paths for each compilation.

```sh
xcrun clang++ -O3 -DNDEBUG -std=c++23 -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    -I "$SOURCE/include" probe.cpp "$BUILD/libglifistore_engine.a" \
    "$BUILD/libglifistore_grammar.a" "$BUILD/libglifistore_storage.a" \
    "$BUILD/libglifistore_foundation.a" -framework CoreFoundation -o "$BINARY"
python3 run.py PRIOR CANDIDATE NEW_OUTPUT_DIR
```

[Raw observations](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/refinements/similar/raw.jsonl) · [Medians by scenario](https://github.com/gipidevdor/GlifiStore/blob/09b8e42b56c5296956318efa4c43e5bc67171973/engineering/evidence/native-sql-predicates-local-2026-12-05/refinements/similar/summary.csv) ·
[Executable identities](binaries.sha256)
