# Native NEON, branchless execution and Metal placement

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2 and Apple Clang 21.0.0.
Native benchmarks use C++23 Release with standard architecture flags. The
reference source is commit `0d7c5285f4c79ed12c1c2216e08e3dd48d54d3a6`.
[Source hashes](SOURCE_SHA256SUMS) · [Archived raw observations](https://github.com/gipidevdor/GlifiStore/tree/0b6a659c9614f51eff57c95730cad2f5909dad1f/engineering/evidence/macos-neon-branchless-local-2026-11-30)

## Packed BIGINT ranges

Partial ranges on checked blocks with at least 16 rows and byte-aligned
deltas compare unsigned NEON lanes, compact ordinal bits and apply the
checked validity bitmap. Complete vectors load exactly 16 bytes. Partial
vectors use fixed-width little-endian reads. The existing byte format,
checked bounds and widths remain the reference. Signed-extreme and exact
unaligned buffer tests passed both with NEON and with the feature macro disabled.
[Operational model](../../../docs/spec/models/bigint-column-block.md#partial-selection-of-byte-aligned-deltas)

| Delta width | Reference median, dense 256 rows | NEON median | Median paired speedup |
| ---: | ---: | ---: | ---: |
| 8 bits | 846.8 ns | 25.4 ns | 33.35× |
| 16 bits | 832.6 ns | 30.7 ns | 27.08× |
| 32 bits | 827.5 ns | 51.1 ns | 16.20× |
| 64 bits | 824.9 ns | 94.5 ns | 8.72× |

Each fixture cycles eight inclusive ranges and checks the exact signed-value
mask before timing and the mask digest after timing. Six fresh processes per
route exercise all permutations of reference, NEON and NEON-disabled order.
The 17-, 67- and 256-row fixtures cover dense, 80% valid and mostly NULL
inputs. NEON won 215 of 216 comparisons over those shapes. The five-row
controls use scalar selection and show a 0.4–3.5 ns absolute median overhead
alongside the new admission check. These are standalone block selections.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/0b6a659c9614f51eff57c95730cad2f5909dad1f/engineering/evidence/macos-neon-branchless-local-2026-11-30/column-delta-paired.csv) · [Instructions](column-assembly.log)

To reproduce the selected route, configure Release with
`GLIFISTORE_BENCHMARKS=ON`, build `glifistore_column_delta_selection_benchmark`
and run it. For the paired comparison, compile the same probe and
`bigint_column_block.cpp` from the stated reference commit with
`c++ -std=c++23 -O3 -DNDEBUG -Iinclude -Isrc`. Compile the selected route with
the current column file and `src/platform/byte_delta_selection.cpp`. A third
route adds `-U__ARM_NEON` to the selected compilation. Run the three executables
once in each of their six orders.

## SQL frontend and binding

Doubled-delimiter decoding counts the exact output size, then writes the
result with a conditional increment. The Apple M4 Release probe for dense
doubled text went from 26.78 to 15.34 µs, with a 1.85× median paired speedup
and eight wins in eight pairs. Disassembly shows NEON `cmeq` in the delimiter
count and `cinc` in the writing loop. Short and undoubled controls were near
parity. Tests compare exact decoded bytes including NUL and high bytes.
[Parser observations](https://github.com/gipidevdor/GlifiStore/blob/0b6a659c9614f51eff57c95730cad2f5909dad1f/engineering/evidence/macos-neon-branchless-local-2026-11-30/cpu-parse.csv) · [Instructions](cpu-unquote-assembly.log)

`ORDER BY` binds large lists through a sorted ordinal index. The default
uses it from 256 projected names and 32 ordering keys. At 10,000 projected
names and 10,000 keys, median end-to-end execution fell from 285.8 to 3.62 ms
with exact rows. At 10,000 names and 32 keys the median paired gain was 1.19×.
Small-list cases verify the linear route. Tests cover repeated keys, missing
names, ambiguous aliases and their statement-order diagnostics.
[Binding observations](https://github.com/gipidevdor/GlifiStore/blob/0b6a659c9614f51eff57c95730cad2f5909dad1f/engineering/evidence/macos-neon-branchless-local-2026-11-30/cpu-order-bind.csv) · [Comparison setup](cpu-sql-reproduction.txt)

## Index routing, page checks and pager admission

Fixed 2- and 8-byte keys compare as normalized unsigned integers while
preserving unsigned lexicographic byte order. Retained views select the next
binary-search span with conditional selection. The disassembly shows `rev`,
`csel` and `csinc`. In the 512-slot random little-endian BIGINT fixture,
lookup medians fell from 76.9 to 54.7 ns per probe and eight of eight
pairs favored the selected route. Mixed variable-width controls were near
parity. Validation of a 16 KiB page with 16 records dropped from 4.40 µs to
0.244 µs when the checker reused NEON for canonical padding. The paired
probe verifies exact results on all 43 shapes.
[Storage observations](https://github.com/gipidevdor/GlifiStore/blob/0b6a659c9614f51eff57c95730cad2f5909dad1f/engineering/evidence/macos-neon-branchless-local-2026-11-30/storage-routing.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/0b6a659c9614f51eff57c95730cad2f5909dad1f/engineering/evidence/macos-neon-branchless-local-2026-11-30/storage-routing-summary.json) · [Instructions](storage-routes-arm64.asm)

An injected directory sync failure used to leave a visible pager that its
next opener could admit without retrying the request. Both create and
reopen now require successful binding before returning a writer. The fault
test checks complete metadata bytes and the second failure before clean retry.
[ADR 0026](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0026-pager-directory-admission.md) · [Native storage checks](storage-checks.log)

## Prepared Metal count

Prepared batches at or below one-third jointly valid rows compact both
columns with the shared validity bitmap. All-invalid batches produce zero
counts on the host. A single row tile writes final counts without a second
dispatch. At 100,000 input rows, 24,989 jointly valid rows and 128 threshold
pairs, the median warm grouped batch fell from 343.8 to 260.4 µs. Preparation
plus the first grouped batch fell from 389.0 to 331.7 µs. For a single
threshold pair, preparation plus the first call rose from 289.6 to 319.3 µs.
The mode is a private prepared experiment, with its caller selecting the
batching policy. The 4,320 scored observations check both tilings against
exact counts and include dense, sparse and empty inputs.
[Observations](https://github.com/gipidevdor/GlifiStore/blob/0b6a659c9614f51eff57c95730cad2f5909dad1f/engineering/evidence/macos-neon-branchless-local-2026-11-30/metal-prepared-paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/0b6a659c9614f51eff57c95730cad2f5909dad1f/engineering/evidence/macos-neon-branchless-local-2026-11-30/metal-prepared-summary.json) · [Comparison setup](metal-prepared-reproduction.txt)

## Verification

All 55 native tests passed under fatal ASan/UBSan with Metal API validation.
The coverage profile also passed all 55 tests and produced 34 separate
executable reports. The review checked vector tails, all four lane widths,
the column fallback, pager retry, and compacted, direct and two-pass Metal
paths. Hardware resource failures and physical persistence remain separate
qualification work. Instruments recorded the default CPU Bottlenecks counters.
Instruction-level branchless claims use disassembly and paired time. The
recording covers aggregate bottleneck categories.

Clang-tidy checked 35 owned translation units with zero failures. The installed
consumer, formatter, workflow inventory and documentation checks passed.
Bounded libFuzzer with fatal ASan/UBSan executed 10,000 frontend cases, 10,000
catalog cases and 2,536 snapshot cases without a reported failure or generated
failure artifact. The snapshot harness reached its time bound.
[Native tests](asan-tests.log) · [Coverage review](coverage-review.txt) · [Analysis](analysis.log) · [Fault witness](fault-witness.log) · [Installed consumer](install-consumer.log)

The source hashes identify the measured revision of this campaign. The
later review iteration changed five listed source files. Reproduction from
the current source therefore applies to the later review campaign.
