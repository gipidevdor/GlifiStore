# Darwin and Apple Silicon native audit

The matched Release probes use a Mac16,3 with Apple M4 arm64, ten CPU
cores, 16 KiB VM pages and 128-byte cache lines. The host runs macOS
27.2.1 (26B131) with local APFS. The compiler is Apple Clang 21.0.0
with macOS SDK 27.2. Each probe identifies its baseline, exact fixture
and selected source. [Environment](environment.log) · [Source hashes](SOURCE_SHA256SUMS)

This publication also retains the catalog and consolidation measurements
from the concurrent cross-layer review. Each set of measurements keeps its
own source identity and reproduction procedure. [Cross-layer review](../critical-review-local-2026-11-30/README.md) ·
[Campaign manifest](CAMPAIGN_SOURCE_SHA256SUMS)

## WAL v3 inspection on Darwin

The inspection pass reads up to four adjacent frames in one `pread`.
The 65,632-byte maximum is four complete 16,408-byte frames. With nine
frames, the actual inspection calls fall from 11 to 5 while requesting
147,832 bytes in both variants, including header and footer. The complete
open uses 26 versus 20 reads. The 257-frame rejection uses a malformed
final frame. Its median paired speedup is 1.109× across 24 matched
observations. The durable controls include the native synchronization
requests and range from 0.988× to 1.000× in the measured fixtures.

The native I/O probe verifies the exact order of the WAL `F_FULLFSYNC`,
parent `fsync`, page writes, anchor writes and main `F_FULLFSYNC` calls,
WAL truncation and the final `F_FULLFSYNC`. A failing group read falls
back to ordered frame inspection so earlier corruption and native I/O
errors keep their diagnostic precedence. The rejection fixtures compare
the main file and WAL byte for byte. [Darwin transfers, faults and reproduction](v3-inspection.md)

## NEON for packed BIGINT ranges

For widths three, five and six, groups of sixteen deltas use exact six-,
ten- and twelve-byte reads. On arm64, `TBL` gathers each field's byte
lanes, `USHL` reconstructs them and `ADDV` compacts their match bits. The
caller applies the checked validity mask. The route admits blocks from
sixteen rows and uses exact scalar byte reads for the tail.

| Dense block with 256 rows | Scalar baseline median | Selected median |
| --- | ---: | ---: |
| Three-bit delta | 861.06 ns | 42.96 ns |
| Five-bit delta | 852.61 ns | 42.78 ns |
| Six-bit delta | 851.11 ns | 42.11 ns |

These shapes won all nine matched pairs for each width. The sparse
256-row controls improved by about 4.6× in paired medians. Short controls,
existing optimized widths and the exact signed-value oracle use the same
probe. The benchmark times standalone checked-block selection.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/native-darwin-audit-local-2026-11-30/split-selection-paired.csv) · [Assembly](split-selection-assembly.txt) ·
[Reproduction](split-selection-reproduction.txt)

## SQL and public value admission

The Pratt parser admits an infix token by kind and canonical operator before
creating owning text. A 256 KiB nonoperator after a 127-unary prefix retains
its exact diagnostic and falls from 2,025 to 78 µs. A valid 128-row INSERT
parse falls from 107.65 to 101.41 µs. Compact SELECT and TEXT controls are
near parity. [Parser observations](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/native-darwin-audit-local-2026-11-30/sql-pratt-paired.csv) · [Reproduction](sql-pratt-reproduction.txt)

An oversized sparse INSERT now reaches the cell budget check before
materializing a row vector for each VALUES tuple. The regression exercises
direct SQL, the transactional append fallback and commit after correcting
the rejected statement. The public parameter boundary rejects a
`Value` without an active alternative before projection and preserves
prior private writes. [INSERT witness](sql-insert-shape-sanitizers.log) ·
[Public parameter witness](core-value-checks.log)

DECIMAL parsing checks the coefficient ceiling before the multiply and add.
The long valid control falls from 32.50 to 30.51 ns
with eight favorable pairs. The overflow control's paired ratio is 0.982×.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/af0d1fec6478f5060110a758b9dbb62a63622e45/engineering/evidence/native-darwin-audit-local-2026-11-30/core-decimal-paired.csv) · [Reproduction](core-decimal-reproduction.txt)

## Integrated verification

The integrated macOS arm64 source passed 60 native tests with fatal ASan
and UBSan, including three experimental Metal suites with API validation.
Nine checks passed under the separate TSan concurrency selection. The
standalone installed-package consumer and the clang-tidy profile passed.
The packed-column suite also passed with NEON disabled at compile time.
[Integrated source hashes](INTEGRATED_SOURCE_SHA256SUMS) ·
[Sanitizers](native-sanitizers.log) · [ThreadSanitizer](concurrency-tsan.log) ·
[Installed package](installed-consumer.log) · [Analysis](native-analysis.log) ·
[Forced scalar](forced-scalar-column.log)

The coverage build passed the same 60 tests and produced 36 independent
executable reports. The source excerpts show all three new NEON widths
and both coefficient-guard outcomes. The dedicated native WAL probe above
exercises the I/O failure branches. The parallel snapshot witness executed
84 mark stores in the worker callback. [Coverage inventory](coverage-inventory.txt) ·
[Selected transitions](coverage-transitions.log)

The seeded fuzz campaign ran 10,000 SQL and 10,000 catalog cases. The
snapshot harness completed 1,152 cases within its configured time budget.
[SQL log](fuzz-sql_frontend.log) · [Catalog log](fuzz-catalog_decoder.log) ·
[Snapshot log](fuzz-snapshot_file.log) · [Verification commands](verification-reproduction.txt)
