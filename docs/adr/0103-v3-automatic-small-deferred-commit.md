# ADR 0103 — Select bounded small-commit checkpoints automatically

## Decision

Use the existing checked deferred-home and installed-redo prefixes for
eligible small public SQL publications under a separately configurable
`enable_small_deferred_commit` policy. A low-level file owner without the
preference keeps its ordinary immediate-retirement behavior. Explicit
metadata intent and retained-redo preferences take precedence, and the
broad explicit deferred-checkpoint preference keeps its original domain.
Automatic small selection never defers retirement on an ineligible
single installed record. The existing automatic large COW domain is
independent.

Sparse point preparation retains its conservative root-reuse reservation
until the actual emitted row, index and catalog path length is known. When
the final two images fit the deferred frame allowance and both fresh
coordinates have been reserved without credits or allocator ledgers, select
the fresh RootSet. This preserves prefix compatibility for eligible mixed
small mutations and keeps root reuse when only the ordinary extent fits.

The [operational model](../spec/models/v3-automatic-small-deferred-commit.md)
defines admission, predecessor ownership, failure outcomes, record and byte
caps, existing prefix checkpoint/recovery obligations and paired verification.
The selected strategy may acknowledge a complete synchronized redo prefix
with the home boundary deferred. A caller can explicitly checkpoint to obtain
the fully synchronized main boundary and empty sidecar. This reuses the
existing persisted modes and introduces no alternate format or authority.

Retain automatic selection by default after the [paired native campaign](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/small-checkpoint-results.md)
of 144 observations. Across the four sustained 24-transaction mixed
profiles (10,000 and 100,000 rows, delta and consolidated), the paired
complete workload ratios are 0.541, 0.533, 0.596 and 0.702. The paired
commit/checkpoint ratios are 0.522, 0.518, 0.500 and 0.591, including
explicit retirement. Single-update/checkpoint combined ratios are 1.043
and 0.995. The small and oversized bulk controls record 1.057 and 0.990.
The checked fresh-root
choice adds at most one home page per otherwise-reused root, with measured
main extent increases of approximately 0.36 MiB over 24 writes. The 100,000-row
delta and consolidated acknowledgement P99 ratios are 1.119 and 1.196.
These tail costs remain visible alongside the sustained gains. The explicit immediate opt-out
preserves the original policy. Native process-loss and fault witnesses
exercise the admitted complete prefixes and ordinary reopening. Physical
media qualification remains independent.
