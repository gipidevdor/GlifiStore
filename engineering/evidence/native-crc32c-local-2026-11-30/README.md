# Hardware CRC32C on Apple M4

Measurements use native macOS 27.2.1 (26B131), Apple Clang 21.0.0, macOS
SDK 27.2 and C++23. The default arm64 compiler target declares CRC and
polynomial multiplication. The M4 exposes both features.
[Environment](environment.log) · [CRC verification source hashes](CRC_SOURCE_SHA256SUMS)

The pending campaign also records a hardware review of SQL tokenization,
packed BIGINT ranges, pager and index controls, and experimental Metal.
[Hardware review and paired observations](hardware-expansion.md)

## Contiguous bytes

The previous checksum already used `CRC32CX` in a serial dependency
chain. The selected storage adapter reads four contiguous lanes in each
1,024- or 256-byte group. It computes the lane remainders independently
and combines them using `PMULL` and one CRC reduction. Serial hardware CRC
consumes narrower tails and the four-byte zeroed wire fields. Assembly also
shows the compiler combining the carryless products with `EOR3`.
[Assembly](crc32c-folded-assembly.txt)

| Unaligned workload | Serial hardware median | Selected median |
| --- | ---: | ---: |
| 16 KiB page | 2,924 ns | 997 ns |
| Masked v2 WAL frame | 2,939 ns | 999 ns |
| Masked v3 WAL frame | 2,938 ns | 1,002 ns |
| Ordered checksum, 128 v3 WAL frames | 379.0 µs | 130.3 µs |
| 8 MiB payload | 1.517 ms | 0.528 ms |

These shapes favored the new path in all 11 pairs. The probe checks every
observation against the portable CRC32C oracle. Some short direct buffers
cost about 1–2.4 ns more per call. [Paired observations](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-crc32c-local-2026-11-30/crc32c-folded-paired.csv) ·
[Probe](crc32c-folded-probe.cpp) · [Reproduction](crc32c-folded-reproduction.txt)

## Fixed-patch checksum maintenance

The v2 patch and after-image paths advance the raw CRC difference over
the unchanged suffix using `PMULL` and `CRC32CX`. The suffix itself is
never read. For page-aligned suffix lengths, advancing the difference took
882.370 → 10.257 ns. Arbitrary lengths up to 64 MiB took 1,932.406 →
26.349 ns. These timings cover the arithmetic in isolation.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-crc32c-local-2026-11-30/crc-shift-paired.csv) · [Reproduction](crc-shift-reproduction.txt)

## V2 replay

Both replay executables used the same reader with the same batched
transfers and exact WAL files. Only the contiguous checksum backend
differed. Rejecting a wrong checksum in the last frame took 1.203 →
0.680 ms at 257 frames and 5.682 → 3.653 ms at 1,025 frames. All 96
pairs per size favored the candidate and verified the expected corruption
and preservation of the main file. At 1,025 valid frames the durable
replay medians were 36.092 → 32.341 ms, with 26 faster pairs out of 32.
The two-frame durable control measured 15.591 → 15.676 ms.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-crc32c-local-2026-11-30/replay-crc-paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-crc32c-local-2026-11-30/replay-crc-summary.txt) ·
[Reproduction](replay-crc-reproduction.txt)

## Equivalence and verification

The checksum oracle covers 108 exact-end bulk fixtures with arbitrary
alignment, intermediate stream checkpoints and four-byte logical masking.
The suffix oracle checks arbitrary raw states, counts through `SIZE_MAX`,
and composition of successive shifts. Both hardware and forced reference
routes passed fatal ASan/UBSan on arm64. Branch counts cover the bulk groups,
serial tails and carryless advance. [Sanitizers](crc-foundation-sanitizers.log) ·
[Branch review](crc-foundation-branch-counts.log)

The full native suite passed 59 tests with fatal ASan/UBSan and Metal API
validation, including the WAL recovery and fault suites. The installed
package smoke and scoped clang-tidy analysis passed. The snapshot fuzzer
completed 3,627 inputs before reaching its time bound. Focused sanitizer
builds passed with PMULL excluded and with native CRC excluded.
[Native tests](native-sanitizers.log) · [Installed package](native-install.log) ·
[Analysis](native-analysis.log) · [Fuzzing](snapshot-fuzz.log) · [Commands](native-verification.txt)
