# ADR 0088 — Copy only dirty column groups and directory paths

## Status

Accepted refinement. The explicitly enabled prepared path passes the native
dirty-group placement fixture. Native comparative qualification governs any
change of default.

## Decision

Use the existing V3 segment manifest, group codecs, immutable page references,
row-directory locators and transactional catalog authority for eligible
prepared consolidation. Retain the original segment identity when the exact
registered predecessor has matching shape, a checked dense BIGINT row extent
and a bounded set of dirty groups. Preserve the existing logical row/table
versions while changing physical placement. Rebuild dirty groups and their
intersecting segment directory paths, and change only row-record overlay
locators to segment ordinals. Reuse unchanged column groups, row directory
paths, schema and primary index. Maintain the ordinary complete construction
and checked fallback. The operation retains a full reached-page validation
pass as a distinct obligation, without decoding unaffected SQL values.

When a separate composite key or missing extent blocks the checked route,
the enabled request delegates an existing complete manifest to ordinary
transaction staging. Require evidence about live row locations there too.
One row-record overlay is sufficient to request ordinary replacement.
Neither nominal prefix equality nor a neighboring key shape proves that a
completed manifest still owns every live row. Keep the existing default,
registered snapshot, layout-only revision and checked key reconstruction.

An acknowledged prepared writer that physically covers every column-bearing
table under the exact original file owner can certify its immutable successor
as fully placed. Record all omitted tables explicitly confined to row
storage in a bounded set of exact TableIds. An incomplete set disables
reuse. A direct single-table SQL writer on a member preserves the whole
set after successful publication. The next explicit request on the exact
qualified successor may return immediately. Track the placed column tables
separately. A direct single-table mutation invalidates only its own column
identity and drops global completion on a column change. During checked
discovery the exact successor can omit unchanged, still-qualified column
directories. Certify the resulting placement only after covering every
omitted identity under the same registered predecessor.
For a checked set of replacements of existing tables, including a merged
group, carry the complete affected identity set on the private plan. Drop
the corresponding column evidence as a unit. Retain global completion
only for a nonempty subset of validated ROW exemptions. Derive identities
from the final file predecessor after any rebase. No transaction snapshot
can lend coverage directly to the new generation.
All other publications start without this volatile evidence.
The decision neither relies on the logical prefix length alone nor
changes how a new or partially covered root reaches physical validation.
A writer still holding the exact registered generation can finish a clean
request after a fresh, complete placement walk. Every non-ROW table must
be independently witnessed or retained under the existing guards. Consume
that result at discovery, before any writer handoff. No new generation,
persistent proof or empty commit is permitted. An unproved request still
uses the ordinary transaction. This refinement requires native verification.

The [operational model](../spec/models/v3-incremental-column-groups.md)
defines the exact owner, guards, state transitions, budgets and recovery
obligations. There is no new persistence discriminator; old manifests and
snapshot-qualified owners remain readable. Default adoption requires the
native comparison and ordinary equivalence gates.
