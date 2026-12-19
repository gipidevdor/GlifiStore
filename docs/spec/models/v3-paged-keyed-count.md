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
| Existing unary BIGINT key and small checked paged tree | Record its complete signed key, bucket coordinate, comparison charge and number of representatives after an ordinary successful lookup. Reuse an exact hit only while that topology is unchanged. Settle the same charge before incrementing that slot's private pending count. Transfer the pending count before reusing its slot or entering the ordinary large-tree path. | Same comparison work, representative and bucket count. Collisions, NULL and topology changes use the ordinary lookup. |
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

For an unfiltered unary BIGINT grouping whose compact source selects
exactly that one nonnullable lane, retain one reusable private Row and
one signed Value in it. The checked unary reader can write directly into
that native cell before each group lookup. The existing representative
comparison, insertion, comparison-work and count operations continue to
consume the same row. This avoids repeatedly constructing the one Value
and preserves the same per-locator checks, source order and first error.

The qualified paged unary count cache has 16 fixed entries. A hit requires
full signed equality and the same representative count as the certifying
lookup. Insertion is the only topology change. The cache is disabled
after 16 distinct representatives, including NULL, so the reached tree
and bucket coordinates stay on their first private page and the reached
representatives stay in the resident key prefix while comparisons are
reused. No omitted probe or bucket update can initiate checked scratch
I/O in this mode. A pending count belongs to one exact existing bucket,
including after a subsequent insertion invalidates its comparison witness.
An ordinary lookup of that key must first transfer that slot's pending
count. A different signed key with the same slot must also transfer it
before reuse. The bucket remains in the first private page until all
pending counts are transferred on the seventeenth distinct key, before
any further spill can occur. Insertion gives groups consecutive node
ordinals starting at zero. The first 17 tree links and count buckets
each fit their first 510-cell private page. The corresponding unary keys,
including NULL, fit the resident key prefix. Their first bucket writes
already succeeded on the ordinary path. Transferring a pending count
therefore requires neither scratch-file access nor allocation. Transfer
all remaining counts before ordered
emission. A rejected scan discards the private buckets and the pending
counts together. Each live ordinal is checked against the directory's
high-water and live caps. The sum of all bucket counts and pending counts
is the number of admitted matches, bounded by the initial index capacity.
Consequently no intermediate count overflows or creates a new checked
bucket failure by deferral. No externally observed update has been moved.
With repeated keys, a certified hit replaces the O(log(G+1)) tree
inspection and private cell read/write with O(1) native count arithmetic
and the exact former comparison debit. A collision, topology change or
spill pays at most one fixed-size transfer per touched slot, plus the
ordinary comparison and spill bounds. Auxiliary space remains O(1).

## Completed small BIGINT groups

The named-table scalar path admits a completed grouping witness only for
an unfiltered source and one nonnullable BIGINT grouping column with a
checked projected BIGINT cursor, whose only compact lane is the grouping
column. Require successful ordinary binding and
the exact parameter count. Require no HAVING, DISTINCT, OFFSET or FETCH
and at most 16 groups. All prepared group projections and ordering are
evaluated through the ordinary output path. The file registry must vouch
for the exact epoch object and owner. Key witnesses by checked epoch,
catalog, table and original grouping ordinal, before compacting it.

| State and guard | Action | Result |
| --- | --- | --- |
| Witness absent | Visit every source row and perform the ordinary grouping lookups, tracking the precise comparison work debited. Collect emitted keys and counts in ordinary key order in a bounded private array. | A provisional witness for the same registered source. An overflow of the group array declines retention without changing output. |
| Stage all output, order it and validate all parameters successfully | Publish the provisional witness under the file commit mutex. | Completed witness with its checked work charge, key sequence and positive counts, or an empty grouping for an empty source. |
| Matching live owner and exact key | Charge the recorded comparison work at the grouping boundary and emit the checked keys and counts through the ordinary projector and sorter. | Owned output with the ordinary labels, projection charges and order. |
| Different owner, epoch, ordinal, unsupported shape, or failure | Use the ordinary traversal or discard the provisional witness. | No newly reusable witness from a rejected statement or partial scan. |

The completed source's immutable page contract preserves every reached
locator, row and typed key validation. A hit does not use a different
catalog, expired owner or unregistered reader. The bounded witness omits
only source traversal and tree comparison after debiting exactly the
ordinary grouping work. Projection and ordering can still fail and
are executed anew. The hit takes O(G) grouping work and independent
O(GK) bounded output for G <= 16 groups and projected width K, plus the
ordinary sort. The miss adds O(1) private state and O(G) bounded retention
to the existing O(N log(G+1)) comparison, source I/O and result bounds.
The cache retains four fixed witnesses without holding any epoch alive.
The owner lock serializes lookup and publication. Only the named-table
database entry uses this cache, with its fixed page-read, locator-visit,
schema and row budgets. The ordinary binding runs under those same
budgets for each call. Every column reference in the admitted group
projections resolves to the same grouping column, and COUNT star does
not demand another lane. The successful miss therefore witnesses the
same compact source lane sequence and admissions on a hit.

Verify nullable and composite keys, repeated values, exact signed zero,
TEXT ordering, HAVING, DISTINCT, an empty table, offset and fetch, and
WHERE error precedence over group projection. Compare the selected
rows and work-limit diagnostic with the ordinary implementation.
