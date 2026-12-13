# Keyed counts over V3 pages

- Status [I] implemented.
- Requirements GFS-SQL-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [checked V3 table source](v3-paged-table-read.md),
  [ordered paged SELECT](v3-paged-ordered-and-aggregate-select.md) and
  [borrowed grouped execution](borrowed-select-input.md).

Admit one named table with direct GROUP BY columns, scalar expressions
over checked group keys, and COUNT star as the aggregate. HAVING may
use the same expressions. The normal binder validates the entire
statement against its pinned schema before the cursor visits a row.
The same statement budget charges predicates, key comparison,
projection, aggregation and ordering in their existing phases.

| State and guard | Action | Result |
| --- | --- | --- |
| Bound keys, FETCH zero | Finish the usual parameter checks without traversing any rows. | Prepared labels and an empty result, or the first binding error. |
| Visit each visible row | Evaluate WHERE and borrow each selected key from the active row. Compare key coordinates in GROUP BY declaration order, using the ordinary Value comparison and text charges. | A checked existing group or one new group in the same comparison order as the resident map. |
| New key | Retain only the first representative's key cells and initialize its count. A unary key is the map key itself. A composite key uses the next compact key ordinal during lookup, then stores that same tuple when it is inserted. | Exactly one immutable key and one count per distinct key. |
| Existing key | Increase the count when another row matches. | The original key representation remains visible for equal keys, including signed zero. |
| Existing unary BIGINT key and small checked paged tree | Record its complete signed key, bucket coordinate, comparison charge and number of representatives after an ordinary successful lookup. Reuse an exact hit only while that topology is unchanged. Settle the same charge before incrementing its checked count bucket. | Same comparison work, representative and bucket count. Collisions, NULL and topology changes use the ordinary lookup. |
| Directory exhausted | Iterate the ordered groups. Bind the representative as one compact row with the original group-column names and their types. Evaluate HAVING and project through the existing scalar and COUNT paths. Apply DISTINCT and OFFSET/FETCH in the existing result order. | Checked result groups or the first reached failure. Empty input yields no groups. |
| Error | Release the private key index and result prefix. | The first reached checked error, with no partially published result. |

NULL is a grouping value. Repeated NULLs share one group. Every other
comparison uses the canonical typed value order, including full TEXT
bytes and the existing signed temporal and decimal comparison rules.
The stored key stays comparison-equivalent to its borrowed candidate
for the lifetime of the map. A change of physical key owner preserves
the map probe sequence and the work of each compared coordinate. Use
the qualified native comparison implementation. Other toolchains
continue through the resident path, which already qualifies its cached
and dense comparison charges against the ordinary sequence.

For N rows and G distinct keys of width K, the source visits each
reached page once in cursor order apart from its documented overflow
reading. Map maintenance takes O(N log(G+1)) comparisons. A comparison
can inspect K coordinates and their admitted text bytes. Resident
group state takes O(GK) value slots and O(G) tree nodes with retained
key payload bounded by the visited catalog byte allowance. The input
row, locator traversal and result have their existing independent
bounds. Selected group counts never exceed the checked live row cap.
The count path retains one key and one count per group. The retained
key extent can still grow with the number and width of distinct keys.
A separate bounded spill owner is required where that working set
is too large. Aggregate group members and keyed ranking have separate
execution contracts.

The qualified paged unary count cache has 16 fixed entries. A hit requires
full signed equality and the same representative count as the certifying
lookup. Insertion is the only topology change. The cache is disabled
after 16 distinct representatives, including NULL, so the reached tree
and bucket coordinates stay on their first private page and the reached
representatives stay in the resident key prefix while comparisons are
reused. No omitted probe can initiate checked scratch I/O in this mode.
Each matched row advances the same checked bucket once. With repeated
keys, a certified hit replaces the O(log(G+1)) tree inspection with O(1)
physical work and the exact former comparison debit. The adversarial
comparison and spill bounds are the ordinary ones plus O(N) constant-size
cache probes and O(1) auxiliary space.

Verify nullable and composite keys, repeated values, exact signed zero,
TEXT ordering, HAVING, DISTINCT, an empty table, offset and fetch, and
WHERE error precedence over group projection. Compare the selected
rows and work-limit diagnostic with the ordinary implementation.
