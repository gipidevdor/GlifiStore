# V3 row directory packing

- Status [I] implemented and locally exercised.
- Requirement GFS-STORAGE-001.
- Composition [SQL catalog publication](v3-sql-catalog-publication.md)
  and [row pages](v3-row-pages.md).
- Evidence [deterministic V3 byte oracle](../../../engineering/evidence/native-v3-critical-review-local-2026-12-12/directory-oracle/byte-equivalence.log).

The private table writer borrows one admitted immutable RowId sequence
for one catalog generation. The original source is the SQL identity owner
or the consecutive one-based ordinals for native table additions. The
writer checks strictly increasing RowIds and the admitted high water
before encoding their records.

| State and guard | Action | Outcome |
| --- | --- | --- |
| A verified record page emitted N slots | Record its physical ID and positive count. Extend the last run only when the page is consecutive and the slot count is unchanged. | Every emitted slot is represented once in record order. |
| A page is distant or has a different slot count | Start one new run. | The same rule handles overflow gaps and variable packing. |
| All row records staged | Traverse stable RowIds again in encounter order and expand the matching page and slot for one directory leaf at a time. | The same ordered directory entries and leaf boundaries as bulk buffering. |
| All leaves emitted | Use the same branch packer with the leaf minima in the same order. | The same physical directory tree and after-image bytes. |
| Admission, allocation or encoding fails | Discard the private plan. | No modification to the current file, WAL or published catalog. |

A run contains only the first physical record ID, the page count and
the number of records per page. Every emitted record and page use the
same successor generation. The current run's page offset is smaller
than its checked count. Its physical address stays inside the already
admitted, consecutive part of the private tail. Every slot starts at
one, advances to its record page's checked count and resets for the next
page. Stable RowIds come from the original owner. Gaps in RowId do not
change slot derivation. A nonconsecutive page or a changed slot count
never uses a synthetic address. No reader follows a run on disk.

For R live rows, G identity runs, P emitted record pages, U physical
record runs and L directory leaves, directory preparation takes
O(R + G + P + L) work including both forward identity traversals.
The output contains one directory entry per live row, using the
[compact leaf geometry](v3-compact-row-directory.md). The pre-existing
mode-0 leaves remain admitted on traversal. Temporary
locator storage changes from R complete entries to U run records
and one bounded leaf. The leaf minima and parent levels still need
O(L) storage. U is at most P and P is at most R. The usual inline
fixed-width table has one run of full pages and at most one short
tail. The worst fragmented case keeps at most one fixed-size run
record per page. Vector growth is amortized, and the original frame,
key and row scratch owners retain their existing bounds. The refinement
issues no extra I/O and avoids refetching cell payload or checksumming
record pages again.

Check exact full-frame hashes against the prior writer with many full
packed pages and a partial tail. Include RowId gaps, record pages
separated by overflow, a directory leaf boundary inside a record
page, and native admission failure before publication. Compare the
protected latency and RSS workload before promoting the local result.
