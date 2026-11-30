# Native code audit cycle

Apple M4 arm64, macOS 27.2.1 (26B131), macOS SDK 27.2 and Apple Clang 21.0.0.
The audited changes integrate with the published Darwin-only tree at
`da70e112e8fa3ae01e6d316a5f86cd8e52d71900`. Baseline and candidate source
identity and tool commands are recorded with each native measurement.
[Sources](SOURCE_SHA256SUMS)

## SQL and installed CLI

Decimal integer tokens like `-09223372036854775808` now parse as the minimum
`BIGINT`. The regressions also exercise the bounded positive maximum, adjacent
out-of-range tokens and decimal-point and exponent forms.
[Frontend model](../../../docs/spec/models/frontend-tooling.md)

An installation with shared libraries now supplies a loader-relative path to
the libraries when the install directories are relative. The smoke check
launches the installed CLI before building a downstream consumer.
[Shared install witness](shared-package.log)

## Dense column codec

The same bounded wire format and diagnostic order govern the optimized
encoder and validator. Native tests compare every encoded bit to an
independent encoder across all 65 widths and check malformed dense blocks
for the earliest overflowing row. The Apple compiler emits NEON reductions
for the aligned 8-, 16- and 32-bit validation loops. Each sample checks exact
fixture values and a digest of its canonical bytes. The paired medians
below use 256 dense rows.

| Delta width | Encode before → after | Open before → after |
| ---: | ---: | ---: |
| 1 bit | 984 → 935 ns | 255 → 14 ns |
| 8 bits | 607 → 172 ns | 431 → 15 ns |
| 16 bits | 865 → 174 ns | 405 → 28 ns |
| 32 bits | 1,607 → 264 ns | 408 → 27 ns |
| 64 bits | 3,714 → 284 ns | 418 → 78 ns |

At three dense rows the one-bit validation measured 10.16 → 13.15 ns.
Nullable cases remain on the existing validation route. The measurements
cover the standalone block codec. [Observations](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-audit-cycle-local-2026-11-30/column-dense-paired.csv) ·
[Probe](column-dense-probe.cpp) · [Reproduction and assembly](column-dense-reproduction.txt)

## Caller-only executor

The admitted caller executes directly when the batch involves one worker or
one index. The test stops at the throwing index and verifies reuse of the
executor for both an ordinary exception and an allocation exception. The
4096-item caller-only batch took 13.824 → 5.951 µs with a median paired
speedup of 2.326×. One index with four configured workers took
10.813 → 6.685 ns. The shared 4096-item control had a paired ratio of 0.999×.
[Observations](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-audit-cycle-local-2026-11-30/parallel-serial-paired.csv) · [Probe](parallel-serial-probe.cpp) ·
[Reproduction](parallel-serial-reproduction.txt) · [TSan](concurrency-tsan.log)

## V2 WAL replay

The recovery reader consumes up to four contiguous frames per transfer.
Each checksum and page ordinal is still validated in stream order. In the
event of a failed bulk read, up to four read-only single-frame inspections
preserve the first failing-frame outcome where it can be observed. A bulk
failure still rejects replay when the subsequent reads validate. Tests cover
a short final batch, duplicate ordinals across a batch boundary, and exact
file preservation on checksum or read failure.

The deliberately late checksum rejection median fell from 1.413 to
1.184 ms at 257 frames and from 6.355 to 5.523 ms at 1,025 frames.
The valid durable fixtures had overlapping distributions, with no
established end-to-end durability-latency improvement. [Observations](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-audit-cycle-local-2026-11-30/dense-recovery-paired.csv) ·
[Summary](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-audit-cycle-local-2026-11-30/dense-recovery-summary.txt) · [Reproduction](dense-recovery-reproduction.txt) ·
[Native read-fault witness](replay-read-fault.log)

## Integrated verification

The native suite passed all 59 tests with fatal ASan/UBSan and Metal API
validation. The separate concurrency campaign passed eight TSan tests.
The installed static CLI and downstream consumer passed, as did their
shared-library counterparts from a relocated macOS installation.
[Native tests](native-sanitizers.log) · [TSan](concurrency-tsan.log) ·
[Static package](static-package.log) · [Shared package](shared-package.log)

With the optional comparison enabled, the original coverage collector
rejected three profiles from an unmapped executable. The revised inventory
and test mapping passed all 59 tests and produced 36 separate reports,
including the production sources exercised by the comparison driver.
The reviewed SQL, codec, executor and WAL outcomes are mapped to their
respective witnesses. [Prior diagnostic](coverage-prior-error.log) ·
[Coverage review](coverage-review.txt) · [Per-executable inventory](coverage-inventory.txt)

The C++ analysis build completed with clang-tidy 23.1.5. Bounded ASan/UBSan
fuzz runs completed 10,000 frontend, 10,000 catalog and 2,660 snapshot
inputs. The snapshot harness reached its time bound. [Analysis](native-analysis.log) ·
[Frontend fuzz](fuzz-sql_frontend.log) · [Catalog fuzz](fuzz-catalog_decoder.log) ·
[Snapshot fuzz](fuzz-snapshot_file.log) · [Commands](verification-reproduction.txt)
