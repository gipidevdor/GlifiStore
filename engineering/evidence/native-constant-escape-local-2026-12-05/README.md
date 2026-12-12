# Constant escape scan

GFS-EVID-NATIVE-CONSTANT-ESCAPE-20261205 measures statement-local preparation
of root character predicates with constant ESCAPE operands. The host was
Apple M4 arm64, macOS 27.2.1 (26B131), with Apple Clang 21.0.0
(clang-2100.4.1.1). Compare prior revision
`e24157ee1dc2bc0248ad159ab8b5bab23587cb5e` and the [candidate patch](source.patch).

## Observations

Times are medians of process medians in microseconds. The reported speedup
is the median of the five paired ratios. The fixture mixes matching and
rejecting values and uses a two-byte Unicode escape. The query checks
in-memory cardinality with one worker. [Archived raw observations](https://github.com/gipidevdor/GlifiStore/blob/95fc983c3a7f581a41f12fe2e8ca4bf2aa4ecd50/engineering/evidence/native-constant-escape-local-2026-12-05/raw.jsonl) ·
[Archived summary](https://github.com/gipidevdor/GlifiStore/blob/95fc983c3a7f581a41f12fe2e8ca4bf2aa4ecd50/engineering/evidence/native-constant-escape-local-2026-12-05/summary.csv)

| Workload | Prior (µs) | Candidate (µs) | Paired speedup |
| --- | ---: | ---: | ---: |
| LIKE with constant ESCAPE, 8 rows | 1.000 | 0.500 | 2.000× |
| SIMILAR TO with constant ESCAPE, 8 rows | 7.709 | 1.541 | 5.003× |
| LIKE with constant ESCAPE, 20,000 rows | 1,748.751 | 455.791 | 3.841× |
| SIMILAR TO with constant ESCAPE, 20,000 rows | 18,462.312 | 476.104 | 38.714× |
| SIMILAR TO without ESCAPE, 20,000 rows | 510.000 | 491.229 | 0.997× |
| SIMILAR TO with row-sourced ESCAPE, 20,000 rows | 18,711.917 | 18,968.333 | 0.987× |

The row-sourced control measured 1.4% higher median elapsed time. The
process peak RSS median was 7.48 MiB for the prior binary and 7.52 MiB for
the candidate. Peak RSS includes setting up both fixture sizes. These
observations cover the admitted patterns and row counts.

## Method and source identity

Both binaries differ only in the independently compiled executor object.
Compare the 46 input translation units of the common Release archives with
the prior source, together with the included headers and grammar generator
inputs. For the measurement, supply prior objects for `database.cpp`,
`catalog_codec.cpp` and `snapshot_file.cpp` ahead of the common Release
archives. The remaining 42 translation units and the grammar generator
inputs match the prior source. The linker maps confirmed that both binaries
selected the supplied objects. Compile all replacement objects with the
exported prior headers. The [candidate source digests](SOURCE_SHA256SUMS)
are relative to the repository root. The prior executor SHA-256 is
`f7352daf94e1f9de851e2be36d966d1afac02fa483febc316b55f255db418ba6`.

Prepare both in-memory fixtures outside measurement. Warm each workload
twice and verify the exact single BIGINT result after every invocation.
Each pair starts both binaries in fresh processes and alternates their
start order. Each process takes 512 observations for each 8-row workload
and 12 observations for each 20,000-row workload. The unescaped and
row-sourced escape cases exercise the existing prepared matcher and the
ordinary evaluator. The probe times `Database::query`, including statement
setup and constructing the result. [Probe source](probe.cpp) · [Runner](run.py)

From a scratch copy of the evidence directory, set `prior_root` to the
exported prior source, `prior_build` to its native Release CMake build with
`glifistore_engine` built and `candidate_executor` to the measured executor.
To reconstruct the candidate from [the patch](source.patch), apply it to a
separate copy of the prior executor at `src/execution/executor.cpp` and use
that copy as `candidate_executor`.

```sh
for source in prior candidate; do
  case "$source" in
    prior) executor="$prior_root/src/execution/executor.cpp" ;;
    candidate) executor="$candidate_executor" ;;
  esac
  shasum -a 256 "$executor"
  /usr/bin/c++ -I"$prior_root/src" -I"$prior_root/include" -O3 -DNDEBUG -std=c++23 -arch arm64 \
    -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    -c "$executor" -o "$source.o"
done
/usr/bin/c++ -I"$prior_root/include" -O3 -DNDEBUG -std=c++23 -arch arm64 \
  -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
  -c probe.cpp -o probe.o
for unit in core/database.cpp catalog/catalog_codec.cpp storage/snapshot_file.cpp; do
  /usr/bin/c++ -I"$prior_root/src" -I"$prior_root/include" -O3 -DNDEBUG -std=c++23 -arch arm64 \
    -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    -c "$prior_root/src/$unit" -o "$(basename "$unit" .cpp).o"
done
for source in prior candidate; do
  /usr/bin/c++ -arch arm64 -Wl,-map,"probe-$source.map" -o "probe-$source" probe.o "$source.o" \
    database.o catalog_codec.o snapshot_file.o \
    "$prior_build/libglifistore_engine.a" "$prior_build/libglifistore_storage.a" \
    "$prior_build/libglifistore_grammar.a" "$prior_build/libglifistore_foundation.a" -framework CoreFoundation
done
python3 run.py
```
