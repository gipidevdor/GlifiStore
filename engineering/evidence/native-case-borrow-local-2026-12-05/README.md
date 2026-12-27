# Borrowed CASE operands

GFS-EVID-NATIVE-CASE-BORROW-20261205 measures the synchronous borrowed
CASE operand path on Apple M4 arm64, macOS 27.2.1 (26B131), and Apple
Clang 21.0.0 (clang-2100.4.1.1). Compare prior revision
`09b8e42b56c5296956318efa4c43e5bc67171973` and the [candidate patch](source.patch).

## Observations

Times are medians of process medians in microseconds. The paired speedup is
the median of the five paired ratios. The fixture stores ascending BIGINT
ordinals and 256-byte TEXT cells. Parameter workloads use 64 KiB of TEXT per
parameter. [Raw observations](https://github.com/gipidevdor/GlifiStore/blob/0e341d395f8a9ef6a1cbd41b66510851438b9e2b/engineering/evidence/native-case-borrow-local-2026-12-05/raw.jsonl) · [Complete summary](https://github.com/gipidevdor/GlifiStore/blob/0e341d395f8a9ef6a1cbd41b66510851438b9e2b/engineering/evidence/native-case-borrow-local-2026-12-05/summary.csv)

| Workload | Prior (µs) | Candidate (µs) | Paired speedup |
| --- | ---: | ---: | ---: |
| CASE selecting a TEXT parameter, 8 rows | 14.229 | 0.542 | 26.302× |
| CASE selecting a TEXT parameter, 20,000 rows | 29,870.730 | 603.167 | 49.523× |
| Nested CASE selecting TEXT parameters, 20,000 rows | 27,015.541 | 1,288.083 | 21.117× |
| COUNT over CASE selecting a TEXT column, 20,000 rows | 1,424.417 | 608.792 | 2.340× |
| CASE selecting a computed BIGINT, 20,000 rows | 3,650.833 | 3,736.271 | 0.983× |
| BIGINT expression without CASE, 20,000 rows | 3,343.416 | 3,427.104 | 0.978× |
| CASE producing an owning TEXT result, 1 row | 3.041 | 2.959 | 1.000× |

The computed CASE and ordinary BIGINT controls measured 2.3% and 2.5%
higher median elapsed time. The median peak RSS was 14.00 MiB in both
versions. Peak RSS covers the whole process, including both fixtures.

## Method and source identity

Both binaries link the same [prior Release archives](archives.sha256)
after independently compiled executor objects. The linker maps selected
the supplied executor in each binary. Both compiles use headers exported from
the prior revision. The [candidate source digests](SOURCE_SHA256SUMS) are
relative to the repository root. The prior executor SHA-256 is
`eed1ed32363884345cf253056a17bcd88c938ec94681a8b7186cc0d6cd2eb5a3`.

Prepare both in-memory fixtures before observation with one configured
worker. Warm each workload twice. Each query is timed through construction
of its result and checked afterward against an exact BIGINT count or TEXT
value. Each pair starts both binaries in fresh processes, with alternating
start order. Each process takes 256 samples for the small operand and owning
output workloads and eight for each 20,000-row workload. [Probe source](probe.cpp) ·
[Runner](run.py)

From a scratch copy of the evidence directory, set `prior_root` to the
exported prior source, `prior_build` to its native Release CMake build with
`glifistore_engine` built and `candidate_executor` to the measured
candidate executor. Apply [the patch](source.patch) to a separate copy of the
prior source to reconstruct the candidate.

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
for source in prior candidate; do
  /usr/bin/c++ -arch arm64 -Wl,-map,"probe-$source.map" -o "probe-$source" probe.o "$source.o" \
    "$prior_build/libglifistore_engine.a" "$prior_build/libglifistore_storage.a" \
    "$prior_build/libglifistore_grammar.a" "$prior_build/libglifistore_foundation.a" -framework CoreFoundation
done
python3 run.py
```
