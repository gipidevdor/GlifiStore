# Changelog

This file records notable changes to the current relational HTAP prototype.
The [release process](docs/development/releases.md) defines versioning and
acceptance evidence.

## Unreleased

### Added

- A [single-page introduction](https://gipidevdor.github.io/GlifiStore/) with a
  runnable in-memory query, a dedicated [Doxygen guide index](https://gipidevdor.github.io/GlifiStore/api/)
  and an [llms.txt](site/llms.txt) index pinned to the published source revision.
- Checked native catalog census reuse for admitted inline BIGINT key
  paths. A complete consecutive slot witness establishes index closure
  and preserves the original logical page-read charge.
  [Catalog census](docs/adr/0090-v3-checked-catalog-census.md)
- Counted V3 row-directory branches and exact live rank for admitted
  fragmented-row sparse equality and range updates. Older uncounted
  branches remain readable, and complete checked traversal establishes
  rank authority. [Counted directory](docs/adr/0091-v3-counted-row-directory.md)
- Bounded table reachability witnesses for explicit reclamation across
  disjoint durable publications, with address-based invalidation and
  independent recovery verification.
  [Incremental reachability](docs/adr/0092-v3-incremental-reachability.md)
- Packed native BIGINT lanes for admitted nonnullable relational source,
  derived and joined rows, under existing statement and database memory
  credits with checked paged spill. [Operator memory](docs/spec/models/operator-memory-authority.md)
- Opt-in V3 metadata COW intent for admitted fresh-tail commits. The
  160-byte WAL marker binds both exact roots and the complete ordered
  virtual image stream; acknowledgement follows main-file synchronization
  and durable marker retirement. [COW intent](docs/adr/0087-v3-cow-intent.md)
- Opt-in bounded group commit for compatible exact-hit BIGINT updates.
  Up to eight callers with disjoint keys share one durable publication.
  Incompatible histories follow the individual commit contract.
  [Group commit](docs/adr/0089-v3-bounded-group-commit.md)
- Incremental explicit consolidation of eligible dense BIGINT column
  groups, retaining qualified unchanged pages and row versions.
  [Incremental consolidation](docs/adr/0088-v3-incremental-column-groups.md)
- Bounded resident key and ordinal arrays for eligible paged JOIN shapes,
  with checked work accounting and paged fallback. The
  [native campaign](engineering/evidence/native-v3-group-cow-2026-12-22/README.md)
  records 930 accepted observations and separate native I/O witnesses.
- V3 transactions stage general INSERT, UPDATE and DELETE through private pages.
  Reads see changes in the same transaction, and commit revalidates the
  affected tables before publishing one WAL plan. General consolidation
  streams typed rows and eligible BIGINT column groups through the same writer.
  [Paged transactions](docs/spec/models/v3-private-paged-sql.md)
- Durable autocommit CREATE TABLE and keyless INSERT prepare and publish
  through the V3 pager. Catalog accounting keeps exact per-table prefixes
  for the acknowledged root. Large indexed SQL intermediates page their
  private frame offsets. [Paged INSERT](docs/spec/models/v3-paged-insert.md)
  · [Paged CREATE](docs/spec/models/v3-paged-create.md)
- Forward-only result frames keep one checked read position for the public page
  reader. Compact BIGINT ordering emits retained rows directly to that reader.
- Paged fixed-width UPDATE and keyless filtered DELETE demote eligible durable
  column segments. Ordered row-backed compound-key DELETE keeps its survivors'
  original record locators. Opt-in consolidation stages eligible BIGINT NOT NULL
  tables in checked groups. [Paged consolidation](docs/spec/models/v3-paged-consolidation.md)
- V3 file-backed SQL with checked 16 KiB pages, typed records, overflow values,
  stable row identities and one redo WAL. Reopen checks the catalog root and
  loads row and consolidated column pages on demand. [Storage format](docs/spec/storage-v3.md)
- An external capacity/performance reference, explicit fivefold stretch targets and
  optional paired native comparisons with exact SQL result checks. The V3 campaign
  records time, peak RSS and file length with and without explicit consolidation
  through 1,000,000 rows and 30 columns. [Native results](engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md)
- A bounded 10,000-column capacity suite covering rejection, mixed storage,
  projection, ordering, typed value roundtrip and persistent reopen.
- Concurrent disjoint-table writer commits with observed-table validation, bounded
  dependency tracking and immutable reader snapshots. File publication stays
  behind the serialized commit authority.
- A C++23 SQL logic test runner, selected public-domain reference cases, pinned
  corpus provenance and optional test-only comparisons.
- INNER, LEFT, RIGHT, FULL and CROSS joins, including NATURAL joins, USING lists,
  derived sources and correlated LATERAL SELECTs on admitted operand shapes.
  [Joins](docs/spec/models/relational-joins.md) · [LATERAL](docs/spec/models/sql-lateral.md)
- Opt-in parallel SELECT input materialization and catalog-wide consolidation
  on one shared bounded executor, with native reference measurements.
- Apple-only product admission, a single owning Darwin VFS backend, explicit
  rejection of non-Apple builds and a bounded source rule for native dependencies.
- Isolated native VFS fault tests for interrupted V3 publication and recovery,
  with checked page generations and exact SQL-visible outcomes.
- An opt-in C++23 V3 commit-cost experiment for explicit transaction commit and
  complete SQL execution at bounded payload sizes.
  [Benchmark contract](docs/development/commit-benchmark.md)
- `SELECT` ordering by projected columns and aliases, with `NULLS FIRST` / `LAST`
  and `OFFSET` / `FETCH` pagination.
- Explicit transactions and bounded input in the CLI, with commit, rollback and
  persistent process tests.
- Prior operational-model requirements and source-derived component state/mode
  specifications, with explicit invariants, refinement and remaining proof obligations.
- Efficient quick/full/race verification profiles, independent public-header checks,
  fixed-seed properties, scoped static analysis, bounded fuzzers and isolated
  per-executable coverage reports; extended scheduled/manual CI campaigns.
- Bounded immutable snapshot publication, SPSC ownership channels and a persistent
  column-consolidation executor with explicit worker limits and completion lifetime.
- Mandatory C++23 source policy, fatal compiler warnings, expected-result compile
  probes and separate ASan/UBSan and ThreadSanitizer verification configurations.
- Contribution, conduct, governance, support and security policies.
- GitHub issue forms, a pull request template and code ownership.
- Pinned GitHub Actions, bounded CI verification, retained verification logs and
  scheduled action dependency updates.
- Reusable CMake presets, a standalone C++23 quickstart and an installed-package
  consumer check.
- A documentation index, an architectural decision template and a release checklist
  with explicit compatibility and evidence requirements.
- Categorized GitHub release-note generation and private vulnerability reporting.

### Changed

- Dense V3 windows seek once on the checked row directory and continue
  through the selected locators. A complete eligible range scan after
  reopen can retain its exact observed coordinates. Terminal COUNT uses
  the acknowledged canonical cardinality and checks the native owner and
  admitted allowances on retained results. Native directory faults avoid
  a duplicate envelope validation, and positional BIGINT append and
  consolidation reuse the checked private row codec and unary key reader.
  [Paired native results](engineering/evidence/native-v3-contiguous-read-2026-12-19/README.md)
- Canonical dense V3 replacements retain bounded construction witnesses
  for narrow, selective windows on the acknowledged native epoch. Private
  transactions share their checked immutable checkpoint. Unary projected
  BIGINT aggregation and checked nonnullable blocks use native lanes;
  private column groups transpose checked cell streams. Large staged
  commits reuse a bounded transfer buffer, with contiguous private prefix
  promotion and the existing WAL validation and synchronization order.
  [Paired native results](engineering/evidence/native-v3-dense-construction-2026-12-19/README.md)
- Private inline BIGINT commits reuse verified canonical cell bytes for
  row records and decode the selected index key after checking all tags.
  Indexed column segments resolve a single row from checked block views
  with bounded scratch. Small completed BIGINT groupings and JOIN metadata
  reuse their exact registered epoch, and checked row-directory leaves
  reuse their admission when decoding locations.
  [Paired native results](engineering/evidence/native-v3-checked-streams-2026-12-19/README.md)
- Direct filtered BIGINT SUM can establish its signed fold during the first
  checked membership pass. Narrow consolidated windows decode selected
  cells from fully verified blocks. Matching narrow row-backed derived
  JOIN operands share complete checked projections, and indexed BIGINT
  point reads and sparse UPDATEs reuse owning cells from the same registered
  V3 binding. [Native first-read and point-reuse results](engineering/evidence/native-v3-first-read-staging-2026-12-19/README.md)
- Complete filtered BIGINT SUM results retain their checked work and value
  under the same registered V3 epoch. Complete ascending narrow windows can
  supply covered derived JOIN operands, with independent result ownership.
  Initial private UPDATEs reuse checked table bindings, and WAL frame decode
  derives the embedded page CRC from the verified frame. The native comparison
  gate admits the reviewed Apple Clang 21000503 and SDK 27.3 combination.
  [Paired native results](engineering/evidence/native-v3-range-sum-reuse-2026-12-18/README.md)
- The verified native comparison paths admit SDK 27.3 for the reviewed
  Apple Clang and libc++ combination. Durable BIGINT scans reuse projected
  row storage, and a narrow consolidated range can reject keys before
  copying the remaining lanes of a checked tile.
  [Native results](engineering/evidence/native-v3-gap-reduction-2026-12-15/README.md)
- Sparse durable UPDATE borrows the statement cursor's checked primary
  binding. WAL write and inspection reuse the verified frame CRC to
  compute the ordered footer CRC without a second payload pass.
  [Private updates](docs/spec/models/v3-private-paged-sql.md) ·
  [WAL transfers](docs/spec/models/v3-bulk-commit-transfer.md)
- File-backed SELECT reuses a bounded set of checked table bindings for the
  same file and exact live epoch. Parsing can reuse immutable shape data
  for exact SQL bytes. Each call binds its own parameters and validates its
  limits. [Read model](docs/spec/models/v3-paged-table-read.md)
- Repeated absent TEXT lookups can reuse a verified key interval. Eligible
  inline TEXT checks borrow record bytes, and narrow BIGINT ranges decode
  selected fields under checked traversal. [Row values](docs/spec/models/v3-row-values.md)
- Contiguous WAL apply groups checked after-images from the existing four-frame
  read window. Verification and write failures preserve the ordered prefix.
  [Transfer model](docs/spec/models/v3-bulk-commit-transfer.md)
  · [Native results](engineering/evidence/native-v3-wal-apply-2026-12-15/README.md)
- Identified V3 transaction rows transfer through bounded private read and
  write windows. Unary TEXT primary-key hits can use the typed V3 index
  when the comparison work is bounded. An admitted inline non-key TEXT
  point UPDATE keeps the index and untouched row locations.
  [Row windows](docs/spec/models/v3-private-append-checkpoint.md)
  · [Indexed reads](docs/spec/models/v3-paged-select-execution.md)
- Durable SELECTs page the admitted sources of LATERAL, derived tables and
  expression subqueries. SQL can spill DISTINCT, grouping representatives and
  ORDER BY keys. The C++ API and CLI consume bounded result pages.
  [Paged statement results](docs/spec/models/v3-paged-statement-results.md)
- Explicit V3 maintenance verifies the current graph and makes unreachable
  pages available for later commits. Dense publication consumes available
  Reserve addresses before extending the tail.
  [Page reclamation](docs/spec/models/v3-page-reclamation.md)
- Admitted autocommit DELETEs and fixed-width UPDATEs stream checked rows
  and share unaffected record pages with earlier snapshots.
  [Paged DELETE](docs/spec/models/v3-paged-delete.md)
  · [Paged UPDATE](docs/spec/models/v3-paged-update.md)
- Table schemas, expanded projections and ORDER BY keys admit up to 10,000
  columns or keys, five times the reference engine's default column count.
  The catalog admits up to 1,000,000 rows per table and 30,000,000 cells across
  tables, subject to a 320 MiB logical catalog charge.
  [Capacity model](docs/spec/models/wide-column-capacity.md)
- Recursive SQL expressions borrow stable leaf values during comparisons and
  aggregation. Results and prepared writes keep owning values.
- Large file commits stage checked V3 page images in a private, unlinked file.
  An eligible predecessor RootSet page can be reused after its reader horizon
  closes. [Private staging](docs/spec/models/v3-private-commit-staging.md)
  · [RootSet reuse](docs/spec/models/v3-root-set-retirement.md)
- Named durable joins stage checked input and intermediate rows on disk. Wide
  ordered durable SELECTs can stage their payloads and recover only the returned
  window. [Paged joins](docs/spec/models/v3-paged-joins.md)
  · [Private SQL rows](docs/spec/models/v3-private-sql-rows.md)
- Eligible single-row primary-key
  updates copy the selected row and the paths needed to publish it. In-memory
  commits can reuse the validated logical charge for the same catalog owner.
  [V3 point updates](docs/spec/models/v3-sql-point-update.md)
- SELECT borrows consolidated columns and row deltas by default. GROUP BY borrows
  key cells, and an unfiltered global `COUNT(*)` uses the logical row count.
- Statement validation and commit account for logical catalog bytes separately
  from V3 page and WAL extent admission.
- V3 anchors, pages and WAL records use checked little-endian codecs and CRC32C.
  The checked page cache binds pins to page incarnations and validates images
  before exposure. [Page cache](docs/spec/models/v3-page-cache.md)
- SELECT borrows immutable catalogs and delta-only rows; UPDATE stages assigned
  values and consolidation moves private delta cells into independent columns.
- `Row::get<T>` returns an expected borrowed const reference, reporting invalid
  indexes and type mismatches through the normal error channel.
- The README and GitHub project description now describe the relational HTAP
  prototype in English.
- Native formatting includes the example sources.

### Baseline and compatibility

- The CMake project version is `0.1.0`.
- File access uses V3 exclusively. An earlier envelope is rejected before the
  WAL is opened or either file is modified. [V3 cutover](docs/adr/0048-v3-sql-cutover.md)
- The [verification status](docs/status.md) records tested scope, and the
  [roadmap](docs/roadmap.md) tracks HTAP work, performance targets and native
  durability qualification.
