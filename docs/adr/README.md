# Architecture decision records

Each record identifies the decision, its status and its verification scope.
The [implementation overview](../architecture.md) describes the live engine.
The [final integration gates](../roadmap.md#final-integration-gates) track the
work required to adopt the paged HTAP design in live SQL.

## Project baseline and native targets

- [0001 Embedded relational HTAP](0001-relational-htap-reset.md)
- [0002 SQL:2023 authority and determinism](0002-sql-standard-determinism.md)
- [0003 C++23 concurrency and publication](0003-cpp23-concurrency.md)
- [0004 Operational models](0004-operational-models.md)
- [0010 Capacity and performance targets](0010-capacity-performance-target.md)
- [0011 Wide schemas](0011-wide-column-capacity.md)
- [0029 Apple-only product and macOS admission](0029-apple-only-product.md)

## SQL, catalog and transactions

- [0013 Table dependencies for concurrent writers](0013-concurrent-table-writers.md)
- [0018 Shared delta row blocks](0018-shared-delta-row-blocks.md)
- [0033 In-memory primary-key updates](0033-memory-primary-key-update.md)
- [0034 Temporal and exact numeric encodings](0034-sql-temporal-decimal-types.md)
- [0035 Time and interval encodings](0035-sql-time-and-interval-encodings.md)
- [0036 Temporal and interval column modifiers](0036-temporal-column-modifiers.md)
- [0037 Consolidation dependencies](0037-consolidation-table-dependencies.md)
- [0039 Primary-key deletion](0039-primary-key-delete.md)
- [0041 Relational read dependencies](0041-relational-read-dependencies.md)
- [0047 Composite primary keys](0047-composite-primary-keys.md)
- [0114 Explicit SQL preparation](0114-explicit-sql-preparation.md)
- [0115 Reader admission withdrawal](0115-bounded-read-withdrawal.md)
- [0116 Statement-local INSERT SELECT](0116-insert-select-snapshot.md)

## Native storage and I/O

- [0009 macOS full file synchronization](0009-macos-full-sync.md)
- [0015 Native file state and I/O admission](0015-native-io-admission.md)
- [0027 Exclusive WAL ownership](0027-exclusive-wal-handles.md)

## V3 storage and cutover

- [0024 Paged HTAP architecture](0024-final-paged-htap.md)
- [0030 Checked typed page roles](0030-v3-typed-pages.md)
- [0032 Durable reserve credits](0032-v3-durable-reserve-credits.md)

- [0048 V3-only SQL publication](0048-v3-sql-cutover.md)
- [0049 Live V3 commit transfer](0049-v3-bulk-commit-transfer.md)
- [0050 Consolidated BIGINT point updates](0050-consolidated-bigint-point-update.md)
- [0051 V3 SQL point append](0051-v3-sql-point-append.md)
- [0052 Cold paged SQL reads](0052-v3-paged-sql-read.md)
- [0053 V3 file root ownership](0053-v3-file-root-ownership.md)
- [0054 Durable V3 BIGINT segments](0054-v3-durable-bigint-segments.md)
- [0055 Durable paged SQL snapshots](0055-durable-paged-sql-snapshots.md)
- [0056 Private V3 commit staging](0056-v3-private-commit-staging.md)
- [0057 V3 RootSet retirement](0057-v3-root-set-retirement.md)
- [0058 V3 page reclamation](0058-v3-page-reclamation.md)
- [0059 Paged V3 DELETE](0059-v3-paged-delete.md)
- [0060 Fixed-width paged V3 UPDATE](0060-v3-paged-update.md)
- [0061 Paged BIGINT consolidation](0061-v3-paged-consolidation.md)
- [0062 Paged keyless INSERT](0062-v3-paged-insert.md)
- [0063 Paged CREATE TABLE](0063-v3-paged-create.md)
- [0064 Page private durable SQL transactions](0064-v3-private-paged-sql.md)
- [0065 Publish streamed V3 table replacements](0065-v3-streamed-table-replacement.md)
- [0066 Concurrent reads during durable V3 transport](0066-v3-durable-read-overlap.md)
- [0067 Compact lossless BIGINT row records](0067-v3-compact-bigint-rows.md)
- [0068 Packed V3 column witnesses](0068-v3-packed-column-witnesses.md)
- [0069 Packed V3 column groups](0069-v3-packed-column-group-pages.md)
- [0070 Compact V3 row directory](0070-v3-compact-row-directory.md)
- [0071 Defer the existing empty WAL file synchronization](0071-v3-defer-empty-wal-sync.md)
- [0072 Bounded checked overflow read windows](0072-v3-bounded-overflow-read-windows.md)
- [0073 Sparse canonical resident WAL transfers (rejected)](0073-v3-sparse-canonical-wal.md)
- [0074 Narrow BIGINT rows with one exceptional lane](0074-v3-narrow-bigint-rows.md)
- [0075 Alternate durable V3 anchor installations](0075-v3-alternating-durable-anchors.md)
- [0076 Retain row-backed physical ownership during consolidation](0076-v3-retained-row-placement.md)
- [0077 Compact row-page slots with relative RowIds](0077-v3-compact-row-page-slots.md)
- [0078 Compact resident V3 redo framing](0078-v3-compact-resident-wal.md)
- [0079 Contiguous TEXT overflow descriptors](0079-v3-contiguous-text-overflow.md)
- [0080 Reuse the live reclamation census](0080-v3-reuse-live-reclamation-census.md)
- [0081 Retain fully installed small redo records](0081-v3-retained-redo-prefix.md)
- [0082 Publish bounded mixed sparse key edits through paged path unions](0082-v3-bounded-sparse-net-publication.md)
- [0083 Validate admitted exact-hit updates by row version](0083-v3-exact-hit-row-validation.md)
- [0084 Large fresh-tail intent with a separately synchronized commit seal](0084-v3-tail-intent.md)
- [0085 Typed coordinate column segments](0085-v3-typed-coordinate-column-segments.md)
- [0086 Separate logical table and physical placement revisions](0086-v3-logical-table-revisions.md)
- [0087 Fresh-tail COW intent](0087-v3-cow-intent.md)
- [0088 Incremental consolidation of dirty column groups](0088-v3-incremental-column-groups.md)
- [0089 Bounded group commit of exact-hit transactions](0089-v3-bounded-group-commit.md)
- [0090 Reuse the checked catalog census and index closure](0090-v3-checked-catalog-census.md)
- [0091 Counted V3 row-directory branches](0091-v3-counted-row-directory.md)
- [0092 Reuse checked immutable table reachability](0092-v3-incremental-reachability.md)
- [0093 Bounded deferred home checkpoints](0093-v3-deferred-home-checkpoint.md)
- [0094 Independent exact-hit publication](0094-v3-independent-exact-hit-publication.md)
- [0095 Persistent BIGINT-pair primary index](0095-v3-bigint-pair-primary-index.md)
- [0096 Mixed-coordinate consolidation](0096-v3-mixed-coordinate-consolidation.md)
- [0097 Deferred retirement of synchronized publications](0097-v3-installed-redo-retirement.md)
- [0098 Fixed-key path copies and checked pair index refinement](0098-v3-pair-index-refinement.md)
- [0099 Bounded primary predicate validation](0099-v3-bounded-predicate-validation.md)
- [0100 Consuming staged publication and automatic large fresh-tail admission](0100-v3-consuming-staged-publication.md)
- [0101 Pair publication witness](0101-v3-pair-publication-witness.md)
- [0102 Bounded primary erasure rebase](0102-v3-bounded-erasure-rebase.md)
- [0103 Automatic small deferred commit](0103-v3-automatic-small-deferred-commit.md)
- [0104 Bounded pair preparation](0104-v3-bounded-pair-preparation.md)
- [0105 Automatic group admission](0105-v3-automatic-group-admission.md)
- [0106 Checked dense row reachability](0106-v3-dense-row-reachability.md)
- [0107 Dense unary index leaves from the checked row pass](0107-v3-checked-dense-index-leaves.md)
- [0108 Explicit unreachable physical range release](0108-v3-unreachable-space-release.md)
- [0109 Verified V3 file backup](0109-v3-verified-file-backup.md)
- [0110 Autocommit snapshot after reader admission](0110-v3-admitted-read-snapshot.md)
- [0111 Scalar scan and result handoff](0111-v3-terminal-scalar-read.md)
- [0112 Direct SQL successor accounting](0112-v3-direct-accounting.md)
- [0113 Conditional checkpoint admission](0113-v3-conditional-checkpoint.md)

The [decision archive](https://github.com/gipidevdor/GlifiStore/tree/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr)
preserves the original records for retired components.

Use the [decision record template](template.md) for a new ADR.
