# Catalog key validation on native Release

Native arm64 measurements compare `8313d2e3eea3cd78dfa2559aefedeeca3f20eb91`
with that checkout plus the two catalog implementation files listed in
[source-sha256.txt](source-sha256.txt). The other linked engine, storage,
grammar and foundation sources are identical. The checked environment is
recorded in [environment.txt](environment.txt).

The probe builds two-column catalogs with an immutable base containing two
thirds of the rows and a row delta containing the rest. Keys are BIGINT or
fixed-length TEXT with a common prefix. Ordered, late inversion and seeded
shuffled inputs exercise constant-space admission, replay and the repeatedly
used disordered path. The probe checks the decoded catalog against the
canonical encoded bytes, count-only extent and delta count on each shape.
The paired script requires a matching encoded size and byte digest between
builds. The catalog test suite separately checks known wire bytes, promotion
under a test-only constant hash, signed zero, schema-scale admission,
normalized zoned timestamps and error precedence.

The runner starts four alternating process pairs per shape and excludes the
first of 13 timed observations per process from the latency median.
[paired.csv](https://github.com/gipidevdor/GlifiStore/blob/b0681f3a5d3562569d510836bbc1f73f1884c6cc/engineering/evidence/native-bounded-design-local-2026-12-02/catalog/paired.csv) includes every observation. [peak.csv](https://github.com/gipidevdor/GlifiStore/blob/b0681f3a5d3562569d510836bbc1f73f1884c6cc/engineering/evidence/native-bounded-design-local-2026-12-02/catalog/peak.csv)
records process peak RSS from the native `time -l` for each process,
including fixture setup, verification, codec outputs and allocator behavior.
[summary.csv](https://github.com/gipidevdor/GlifiStore/blob/b0681f3a5d3562569d510836bbc1f73f1884c6cc/engineering/evidence/native-bounded-design-local-2026-12-02/catalog/summary.csv) combines the medians. Timing excludes fixture
construction and database file I/O. Results qualify the measured catalog
codec shapes. Process peak variation is visible on the disordered controls.

## Reproduction

From the candidate checkout, archive the reference into a temporary directory
and use the pinned native formatter for both builds. Build `glifistore_engine`
with the following flags and link [probe.cpp](probe.cpp) against the reference
static libraries to create `probe-ref` next to [run.py](run.py).

```sh
export CLANG_FORMAT="$PWD/.tools/venv/bin/clang-format"
cmake -S "$reference_source" -B "$probe_build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build "$probe_build" --target glifistore_engine --parallel 2
xcrun clang++ -std=c++23 -O3 -DNDEBUG -I"$reference_source/src" \
  -I"$reference_source/include" "$probe_dir/probe.cpp" \
  "$probe_build/libglifistore_engine.a" "$probe_build/libglifistore_storage.a" \
  "$probe_build/libglifistore_grammar.a" "$probe_build/libglifistore_foundation.a" \
  -framework CoreFoundation -o "$probe_dir/probe-ref"
```

Copy `src/catalog/catalog_codec.cpp` and `src/catalog/bounded_borrowed_keys.hpp`
from the candidate checkout to the corresponding reference paths. Rebuild
the target in the same build tree and repeat the link command with output
`"$probe_dir/probe-bounded"`. Run `python3 "$probe_dir/run.py"` in an otherwise
idle native measurement window. The runner emits all three CSV files beside
the probe executables.
