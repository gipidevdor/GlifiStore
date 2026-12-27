# V3 ordered BIGINT primary index build

- Status [I] implemented for packed unary BIGINT tables.
- Requirement GFS-STORAGE-001.
- Evidence [byte-equivalent native writer fixture](../../../engineering/evidence/native-v3-algorithm-review-local-2026-12-12/index-oracle/byte-equivalence.log).
- Composition [SQL catalog publication](v3-sql-catalog-publication.md),
  [row directory packing](v3-row-directory-packing.md)
  and [primary index](v3_primary_index.md).

The private table writer borrows the admitted logical rows and stable
RowIds for one immutable generation. A packed delta with an inline
all-BIGINT row and a unary BIGINT primary key can establish a strict
signed key order while emitting those records. An observed comparison
must use the real key in the borrowed row at its bound ordinal. The
writer does not depend on a cached sort or on key distance inferred
from endpoints.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Packed source and unary BIGINT key | During ordinary record encoding compare each encountered key with the preceding admitted key. Retain one signed value while the sequence increases. | Strict witness, or an exact inversion or equality. |
| Checked strict order and directory finished | Read the same immutable packed keys and RowIds in forward order. Box only the current leaf group for the shared codec. | Canonical leaves and their signed minima. |
| Equality or inversion | Use the existing general collection, sorting and index encoder on the same row sequence. Start from the first logical row and preserve stable RowIds. | The ordinary sorted index or the ordinary first key diagnostic. |
| Other types, layouts or wide row streams | Keep the ordinary path and its checked TEXT overflow locations. | No sparse-key assumptions. |
| Leaf groups emitted | Promote their minima through the same bounded branch builder. Box only the current branch for the shared codec. | An identical root and ordered after-image sequence. |
| Admission, allocation or encoding fails | Discard the private plan. | No modification to the current file, WAL or published catalog. |

BIGINT keys occupy eight canonical index bytes. Signed comparison and
the bound key column select the same order as the general typed index.
The row page and directory continue to name exactly the row identities
used by the index. The first signed key is admitted without a sentinel,
and comparing two keys performs no signed subtraction. The shared leaf
and branch encoders validate each group and emit the same bytes and
boundary adjustments as the reference route. Leaf key borrows exist
only while the leaf scratch is retained. The next group reuses the same
bounded scratch. Parent summaries own only a signed minimum and a page
reference.

The extra strict-order check is fused with already borrowed inline
records. A successful route revisits the packed key cells in bounded
row spans. With R live rows, G stable RowId runs, B packed spans, D
logical-to-physical deletion runs and L index leaves, the index work is
O(R + G + B log(D + 1) + L) plus the required output I/O. Temporary
index storage is one maximum node and O(L) typed summaries. Prior frame,
row and directory budgets still bind publication. On inversion the
failed proof adds at most one comparison per row encountered before
ordinary collection and sorting. Mixed tables and non-BIGINT keys keep
the original first-failure order. The refinement defers any fallback
key allocations until real key disorder has been observed. Allocation
failures stay private and cannot arm WAL.

Verify complete file-image equivalence with a prior native writer for
negative keys, signed extremes, sparse RowIds, multiple leaves, a final
short group and at least one branch level. Control reverse and
nonmonotone BIGINT keys, duplicate rejection and mixed or overflow
types. Compare whole-operation RSS and latency over the admitted
protected workload before accepting a performance claim.
