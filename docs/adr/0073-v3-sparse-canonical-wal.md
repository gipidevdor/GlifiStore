# ADR 0073 — Sparse canonical resident WAL transfers

Rejected on 2026-12-22 following native performance evaluation for
GFS-STORAGE-001 and GFS-TX-001.

The evaluated transfer strategy retained the complete canonical WAL byte
stream, checksums and synchronization order. In a bounded resident plan
of up to 32 pages, positional writes omitted only previously validated
zero padding. The ordinary footer offset established the full logical
extent. Independent exact-byte and fault oracles passed, including partial
transfers across the omitted gaps and complete redo after synchronization.

On the admitted Apple arm64 macOS 27.3 (26C62) APFS host, a three-frame
native witness reduced requested WAL writes from 49,384 to 12,520 bytes.
Both the full and sparse files occupied 53,248 allocated bytes after sync.
The rejected intermediate run captured manifest SHA-256
`7bd745226f41fd5727f1c6b0f1b51271092f55b6a3b47c2c6e2a5b5ebf7b2d78`,
paired against the exact compact-overlap baseline
`c10331cd26c2d4dcdd9d8b63ac368c1a7a302d6f`. The integrated attempt did
not reach accepted performance qualification. Synchronization of the
workspace added duplicate source filenames during measurement, while
the original attested source hashes remained equal. The diagnostic
observations informed the decision to remove the trial. In the three-pair
1,000-row, 100-iteration CRUD control, process-attributed writes increased
from 260,329,472 to 264,486,912 bytes in delta and from 260,907,008 to
264,994,816 bytes in consolidated layout. Paired median ratios were
1.01594 [1.01579, 1.01599] and 1.01572 [1.01565, 1.01584]. System CPU
increased by paired medians of 2.7% and 4.2%, with no material mixed writer
service or singleton commit latency gain. These process counters are
diagnostic observations from the rejected intermediate run. Causal
attribution and measurement of device traffic require separate isolation.
Splitting contiguous transfers can add native write and extent-management
work when allocation is unchanged.

The storage owner retains its existing complete-frame scatter transfers
and full logical extent, as specified by the
[bulk commit transfer model](../spec/models/v3-bulk-commit-transfer.md).
The sparse writer and its trial-only fixtures are removed. This rejected
observation is historical design evidence. Qualification uses the source
with the ordinary complete transfer strategy.
