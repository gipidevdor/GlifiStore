# ADR 0101 — V3 checked pair publication witness

## Decision

Carry exact pair completeness from the canonical private row/index builder or
an independently checked checkpoint. Admit a single selected row-backed pair
mutation only when the retained capability still agrees with the current
registered writer epoch and actual table descriptor, cardinality and selected
RowId. Fresh-tail placement is admitted before any optional remeasurement.
The ordinary checked predecessor route remains available without the trusted
capability. For an admitted UPDATE, copy the changed row path and either retain
its unchanged pair index or apply the two exact key edits using the existing
sparse fixed-width primary writer.

For a native terminal pair miss, an acknowledged complete row-backed fixed
BIGINT construction can establish absence after the ordinary index probe and
checked conservative traversal admission. A new or unproved owner retains
its authoritative full directory confirmation; eligible dense row records use
the existing checked pair projection so all value extent and tag obligations
remain checked. The [operational model](../spec/models/v3-pair-publication-witness.md)
defines the owner, cardinality, error and resource bounds.

## Consequences

The format and durable protocol remain unchanged. Mutation preparation still
settles the ordinary full SQL transformation and complete key uniqueness.
Only the checked successor paths and redundant commit-time census change.
A cold miss on a lazy reopened owner without complete construction authority
continues to require an authoritative traversal. The bounded proof is issued
only with actual successful construction under the current file owner. Native
qualification must measure hit, first miss, repeated miss, private prepare,
commit, file growth and residency with exact paired source and independent
whole relation oracles.

## Native observations

The paired Release campaign accepted 54 complete observations against prior
revision `88e0d233f87a8a6aced32d72fda8927cdc5b089a`, including separate reopened
and acknowledged-construction profiles at 1,000, 10,000 and 100,000 rows.
At 100,000 rows, the first negative query on the acknowledged construction
fell from 5.542 ms to 0.143 ms, with a matched candidate/prior ratio of 0.0262.
The reopened profile's durable key-changing UPDATE and DELETE, including
their checkpoints, fell from 46.819 to 17.151 ms and 53.353 to 14.450 ms,
respectively. The main extent after loading was 8.5 MiB in both arms. After
both mutations it fell from 17.0625 to 8.75 MiB. Process write bytes fell from
65.77 to 41.04 MiB and median peak RSS was 14.375 MiB in each arm. The
reopened first miss still took 5.730 ms and private UPDATE/DELETE preparation
still took approximately 110 and 70 ms. Positive and repeated negative hit
paths retain their existing contract, including the observed small increase
in median repeated miss latency at this scale. The separate canonical profile
also observed slower load and private prepare medians at 100,000 rows.
These observations leave a substantial remaining comparison gap in mutation
preparation, first unproved absence and retained storage.

See the [reopened campaign](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-results.md)
and [acknowledged-construction campaign](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/pair-canonical-results.md)
for all measured boundaries, the external reference, matched ratios, exact
row oracle, commands and source identities.
