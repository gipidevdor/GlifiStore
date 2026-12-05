# Native RSS and multi-metric verification

GFS-EVID-NATIVE-RSS-ROUND-20261205 covers four changes on the preceding
native candidate. To recreate the verified source, export revision
e6312ff51983f2a51aaa45bb99a2561c0e19ef1e, then apply the two source patches
of the [grouping and checkpoint](../native-group-checkpoint-local-2026-12-05/README.md)
and [subsequent engine iteration](../native-engine-iteration-local-2026-12-05/README.md)
records in that order. Apply [this iteration](rss-round.patch) and check
the [source digests](SOURCE_SHA256SUMS) in that tree.

- Same-extent borrowed durable commits reuse the checked payload owner and
  apply the admitted dirty slices only after retirement. The sparse, dense,
  owning and extent-change paths have separate oracle cases.
- Qualified compact ORDER BY windows admit up to 4,096 emitted rows.
  A deep offset does not enlarge the materialized output, and a provably
  exhausted window charges admitted work without allocating candidate keys.
- Packed consolidated BIGINT primary columns use eight-byte signed cells.
  Typed membership borrows stable cells across the base and delta. The
  offline import adapter provides stable canonical scalar references for
  its existing index builder.
- A fresh row-record page builder preserves its checked coordinates in
  exclusive storage and emits each slot once. Full input validation still
  guards ordinary page mutation and open.

The full native final-source runs passed all 90 Release and all 90
ASan/UBSan CTest entries. ThreadSanitizer passed 13 concurrency entries
and the competing writer fault check. The installed package consumer also
passed. New witnesses cover stale/detached readers, exact persistent bytes,
partial tails, failed preparation and indeterminate WAL recovery,
large or exhausted sort windows, dense signed keys, and canonical record
pages across all admitted page sizes.

[Release](release-tests.log) · [ASan/UBSan](sanitizers-tests.log) ·
[ThreadSanitizer](races-tests.log) · [Writer fault](races-writer-tests.log) ·
[Installed consumer](installed-consumer.log)
