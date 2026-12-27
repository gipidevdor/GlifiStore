# Prepared Metal filter and count

Native Release on Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang
21.0.0, C++23, CMake 4.5.0, Ninja, and the standard target settings. [Source hashes](SOURCE_SHA256SUMS)

The experiment answers independent `COUNT(*)` predicates of the form
`a > ? AND b > ?` over two reusable typed BIGINT columns. The two native
dispatches produce one count per threshold pair behind one command completion.
A batch returns up to 512 bytes. Each trial verified the complete vector of
counts against an independent scan of the tagged values. [Operational model](../../../docs/spec/models/metal-bigint-count.md)

## Where the measured paths fit

The comparison below starts with typed inputs and an already open Metal
context. It includes input preparation once and estimates total time over
the stated number of batches by multiplying each trial's warm batch time,
adding its preparation costs, and then taking the median. The faster CPU path
in each row is chosen by the same rule over all applicable CPU candidates.

| Rows | Threshold pairs per batch | Batches per preparation | Metal | Best CPU |
| ---: | ---: | ---: | ---: | ---: |
| 100,000, all valid | 128 | 1 | 1.603 ms | 3.262 ms, borrowed scan |
| 100,000, all valid | 128 | 8 | 12.398 ms | 16.935 ms, index |
| 100,000, all valid | 128 | 16 | 24.716 ms | 17.374 ms, index |
| 100,000, nullable | 128 | 1 | 1.813 ms | 2.449 ms, compacted scan |
| 100,000, nullable | 128 | 4 | 7.050 ms | 9.499 ms, compacted scan |
| 100,000, nullable | 128 | 8 | 14.051 ms | 10.009 ms, index |

Metal won all 30 matched first-batch comparisons at 100,000 rows and 128
pairs in both distributions with the open context. With tagged input and
its packing cost, the same two medians were 2.296 vs 3.954 ms and 2.581 vs
3.216 ms. At 32,768 rows with 128 pairs, the open-context typed first batch
favored Metal in 29 of 30 all-valid trials and in one of 30 nullable trials.
At 100,000 rows and 32 pairs, the best CPU scan had the lower first-batch
median in both distributions. These are fixture observations and sampled
reuse counts.

Context opening took a median of 55.9 ms across three fresh processes. Including
opening in the lifecycle estimates favored the CPU on every tested shape and
reuse count. A prepared CPU index answered the 100,000-row, 128-pair batches
in 55.8 µs for all-valid and 50.5 µs for nullable input. Its preparation costs
were about 16.5 and 9.6 ms, respectively. Requested Metal numerical buffers
occupied 1,663,192 bytes. The CPU index retained 15,200,000 and 10,429,176
logical bytes for those fixtures. Counts exclude allocator, object, driver and
transient storage overhead. [Raw observations](https://github.com/gipidevdor/GlifiStore/blob/e5c398e4c01c0708f2ace8dc78f9c85cf55521b8/engineering/evidence/metal-fused-count-local-2026-11-30/counts.jsonl) · [Complete summary](https://github.com/gipidevdor/GlifiStore/blob/e5c398e4c01c0708f2ace8dc78f9c85cf55521b8/engineering/evidence/metal-fused-count-local-2026-11-30/performance-summary.json)

The use case witnessed here is a short series of large predicate batches with
an open context and no prebuilt CPU index. Single thresholds and sustained
reuse favor CPU paths in the measured shapes. SQL keeps its CPU execution path.
A SQL comparison would need an admitted way to batch independent statements,
classify typed inputs, charge their work and deliver separate results in the
proper snapshot lifetime. [Metal command completion](https://developer.apple.com/documentation/metal/performing-calculations-on-a-gpu)

## Reproduction

Use the Release targets in the [macOS optimization guide](../../../docs/development/macos-optimization.md)
and run the benchmark in three fresh processes. Their output is concatenated
in process order, with a `setup` record marking the start of each process.

```sh
: > counts.jsonl
for trial in 1 2 3; do
  build/glifistore_metal_bigint_count_benchmark >> counts.jsonl
done
```

Each process covers 1,024, 32,768 and 100,000 rows, with all-valid and
independently nullable columns. Each shape uses batches of 1, 8, 32 or 128
threshold pairs. Five warm-up trials precede ten reported trials. Fixtures
use seed 82415 with deterministic, changing thresholds shared by all routes
in each trial. Route order rotates across the five backends. Each measured
sample repeats the same query within that trial once for tagged CPU and Metal,
three times for typed and compacted CPU scans, and 32 times for the index.
The divisions by `calls` normalize those batch times. There are 3,600 exact
result-verified observations plus three setup observations.

For lifecycle results, sum the per-trial batch time multiplied by the reuse
count and that trial's `typed_prepare_ns` plus `index_build_ns`. For tagged
input include `tagged_pack_ns` and allow the tagged CPU scan. Estimating a
fresh Metal context adds the `setup` time from the corresponding process.
Warm and lifecycle values include encoding, command wait and compact readback
on GPU. They exclude SQL parsing, data visibility work and moving result rows.

## Verification

The native test exercised 109 nonempty Metal invocations with strict ties,
signed extrema, independent validity, tile tails, re-preparation and moves.
An independent ASan/UBSan harness compared 7,680 exact counts per CPU mode and
verified checked rejection before output writes. Apple Clang generated NEON
comparisons and reductions in the dense CPU loops. The full Debug ASan/UBSan
build passed all 51 CTest entries and the installed-package consumer. Scoped
clang-tidy included the Metal bridge and both C++ benchmark units. Source
coverage collected 30 per-executable reports and records the host encoding
and completion paths exercised by the focused Metal test.

The initial sanitizer run exposed a nondeterministic WAL corruption fixture.
Writing a constant into a checksum byte could reproduce the original byte.
The fixture now toggles one bit to exercise corruption on every invocation.

- [Release Metal test](release-count-tests.log) · [CPU oracle and NEON witness](cpu-verification.log) · [ASan/UBSan](asan-tests.log)
- [Installed consumer](install-consumer.log) · [Formatter](format.log) · [Documentation gate](documentation.log)
- [Analysis](analyze-kernels.log) · [Coverage](coverage.log) · [Metal source coverage](coverage-metal.json) · [Framework links](linked-frameworks.log)
- [Initial storage test result](wal-test-initial.log) · [Repeated deterministic storage check](wal-test-repeat.log)
