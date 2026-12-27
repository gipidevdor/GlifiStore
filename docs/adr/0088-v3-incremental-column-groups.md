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

The [operational model](../spec/models/v3-incremental-column-groups.md)
defines the exact owner, guards, state transitions, budgets and recovery
obligations. There is no new persistence discriminator; old manifests and
snapshot-qualified owners remain readable. Default adoption requires the
native comparison and ordinary equivalence gates.
