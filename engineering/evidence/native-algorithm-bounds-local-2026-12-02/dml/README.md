# Bounded generic DML key validation

The native Release probe uses the source at the start of this review as its
control. That source includes the previous bounds changes in addition to
commit 8313d2e. The [campaign reproduction](../README.md) describes the
control-source patch. The scoped digests identify the
[control sources](CONTROL_SOURCE_SHA256SUMS) and [candidate sources](SOURCE_SHA256SUMS).
The only candidate object replacements are the executor and the catalog codec.
The codec replacement changes the path of the shared membership header.
Benchmarks run on the native arm64 host described in [environment.txt](environment.txt).

Each case uses a private two-column catalog and executes the same parsed
UPDATE, changing one non-key payload. Binding, traversal, row validation and
candidate mutation are timed. Fixture creation, catalog-owner copies made
before each call and the exact per-row oracle run outside the interval.
The TEXT key is 127 bytes including an embedded zero. The mixed TEXT
fixture puts two thirds of its rows in a column base and the rest in delta
before UPDATE. The process separately checks the duplicate-key diagnostic
on each keyed shape. Each process omits one warmup, then every observed
call checks its affected-row count and all typed rows including encounter order.

| Key and row count | Median control | Median candidate | Median paired candidate/control |
| --- | ---: | ---: | ---: |
| Ordered BIGINT, 16 | 3.542 µs | 2.250 µs | 0.635 |
| No key, 50,000 | 4.769 ms | 4.767 ms | 0.994 |
| Ordered BIGINT, 50,000 | 8.940 ms | 4.901 ms | 0.551 |
| Shuffled BIGINT, 50,000 | 9.004 ms | 6.762 ms | 0.741 |
| Late BIGINT inversion, 50,000 | 8.938 ms | 5.791 ms | 0.646 |
| Shuffled TEXT, 50,000 | 13.137 ms | 8.551 ms | 0.653 |
| Shuffled mixed base/delta TEXT, 50,000 | 16.405 ms | 11.235 ms | 0.694 |

Each of seven shapes has seven process pairs. Variant order alternates and
shape order is deterministically shuffled. Timing columns take the median
of each process median across a population. The ratio column takes the
median of the process-pair ratios. Per-process RSS includes the owned
fixtures, allocator state and probe verification outside the timing
interval. The shuffled BIGINT peak rose by 22.4%. Peak RSS fell by about
13.9% in both TEXT cases. These measurements cover the generic DML
executor and its fixture layouts. Durability, parsing and caller-side
transaction setup have separate costs.

[Raw pairs](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/dml/paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/dml/summary.csv) · [Runner](run.py) · [Probe](probe.cpp)

## Reproduction

Set CONTROL to the pre-turn control source, CANDIDATE to the candidate source,
BASE_BUILD to the control Release build and EVIDENCE to this directory.
Use a scratch SCOPE with no application data. Follow the campaign's pinned
format and native setup requirements before using these commands.

```sh
cmake -S "$CONTROL" -B "$BASE_BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BASE_BUILD" --target glifistore_engine --parallel 3
mkdir -p "$SCOPE/core"
cp "$CANDIDATE/src/core/bounded_borrowed_keys.hpp" "$SCOPE/core/"
compile() {
    xcrun clang++ -O3 -DNDEBUG -std=c++23 -arch arm64 \
        -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow \
        -Wold-style-cast -Werror=unused-result \
        -I "$SCOPE" -I "$CONTROL/src" -I "$CONTROL/include" "$@"
}
link_probe() {
    compile "$EVIDENCE/probe.cpp" "$@" \
        "$BASE_BUILD/libglifistore_engine.a" "$BASE_BUILD/libglifistore_storage.a" \
        "$BASE_BUILD/libglifistore_grammar.a" "$BASE_BUILD/libglifistore_foundation.a" \
        -framework CoreFoundation
}
compile -c "$CANDIDATE/src/execution/executor.cpp" -o "$SCOPE/executor.o"
compile -c "$CANDIDATE/src/catalog/catalog_codec.cpp" -o "$SCOPE/catalog_codec.o"
link_probe -o "$SCOPE/probe-control"
link_probe "$SCOPE/executor.o" "$SCOPE/catalog_codec.o" -o "$SCOPE/probe-candidate"
python3 "$EVIDENCE/run.py" "$SCOPE/probe-control" "$SCOPE/probe-candidate" "$SCOPE"
```
