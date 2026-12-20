# Capacity and performance targets

Status: **required product targets, largely unimplemented**. This specification
records GlifiStore's minimum capacity and practical capability profile, with a
fivefold capacity/performance stretch goal where meaningful. A schema milestone
or a passing benchmark establishes progress only within its stated scope; it does
not establish complete equivalence with the external reference engine.

[ADR 0010](../adr/0010-capacity-performance-target.md) selects the comparison
policy. Requirements GFS-REFERENCE-001 and GFS-REFERENCE-BENCH-001 must keep current
implementation, tested envelope, representational ceiling and target separate.

## Reference and units

Reference profile recorded on 2026-11-29. Record the actual linked library
version, source identity, compile options and effective limits in each comparison.
Distributor builds can select different defaults. Decimal bytes and binary units
must not be interchanged: `1 MiB=1048576` bytes,
`1 TiB=1099511627776` bytes.

| Resource | External reference profile | GlifiStore target and interpretation |
| --- | --- | --- |
| Columns | Default 2000; configurable ceiling 32767 | First milestone 10000 = 5x default. Full ceiling parity still requires at least 32767. |
| Sources per join | 64 | Admit 64 sources per SELECT block under the [join resource model](models/relational-joins.md#resource-bounds-and-refinement). |
| String/BLOB and encoded row bytes | Default 1000000000; string/BLOB ceiling 2147483645 | At least the reference ceiling; 5000000000-byte practical stretch profile requires wider lengths and overflow storage. BLOB support is separate work. |
| SQL text bytes | Default 1000000000 | Minimum 1000000000; stretch 5000000000 with bounded streaming parsing/admission. |
| Host parameter numbers | Current default 32766 | At least this profile; stretch 163830, with independently bounded allocation and expression representation. |
| Expression depth | Default 1000; a compile-time zero can remove the cap | At least 1000; a 5000-depth profile needs an iterative or otherwise stack-safe implementation. Do not claim parity with an unbounded option using a larger fixed constant. |
| Database pages/file | 4294967294 pages; default 4096-byte pages, maximum 65536-byte pages | Addressability and checked offsets must cover the exact capacities below; an allocation policy or filesystem can admit less. |
| Tables/indexes | Bound by file pages and memory rather than a small fixed schema cap | Remove the prototype's fixed 128-table ceiling through paged/lazy schema and explicit resource admission. |
| Rows | Theoretical 2^64; file capacity is reached first | Scale with admitted storage and checked record identity/counts. Multiplying that theoretical count by five is not a valid 64-bit design. |

With default-size pages, the reference profile addresses exactly
`17592186036224` file bytes.
At its maximum page size it is `281474976579584` bytes, approximately 281.475 TB
or almost 256 TiB. The fivefold maximum-file stretch is `1407374882897920` bytes,
approximately 1.407 PB. These are representation/design targets, not allocations
to perform in routine tests or a statement that the local filesystem supports
such files. The filesystem, device and configured quota remain independent bounds.

The [current SQL envelope](client-semantics-v1.md) admits 1,000,000
stored rows per table, 30,000,000 stored cells per catalog and a 320 MiB
logical catalog byte limit. The V3 pager applies separate file and WAL
budgets. Query execution has separate work and materialization bounds.
The [single-file V3 witness](../../engineering/evidence/native-v3-sql-capacity-local-2026-12-11/README.md)
exercises a table at both row and cell bounds.
The [native scale comparison](../development/reference-comparison.md#one-durable-table-at-1000000-rows-and-30-columns)
exercises this dataset in both the delta and consolidated layouts. Keeping the
same rows across those layouts preserves the logical catalog charge while
physical file extent, WAL traffic and peak RSS can differ. The tested
10,000-column table width and million-row count are independent ceilings.
The catalog-wide cell and byte budgets bound the shapes that can combine them.
For example, 10,000 columns already reach the cell ceiling at 3,000 rows,
before assessing the logical byte charge.

A release may describe a narrower tested envelope precisely. An unqualified
capacity-parity claim requires reviewing both the default profile and
applicable configurable ceilings, not selecting only the easier reference.

The [final paged design](storage-v3.md) specifies a signed-offset wire ceiling,
bounded open and streaming redo. The [integration gates](../roadmap.md#final-integration-gates)
require independent evidence for the declared logical, host and measured limits.

## Capacity acceptance

The reference capacity floor must be attained on ordinary database opens and
SQL calls using the standard defaults.

Capacity acceptance requires all of the following for the declared envelope:

1. Checked dimensions, offsets, lengths, identifiers and multiplication across
   public APIs, SQL, catalog, execution, WAL/recovery and persistent codecs.
2. Data volumes larger than RAM without requiring a complete decoded database,
   complete catalog payload or complete result in memory. Use bounded caches,
   incremental persistence and incremental/streaming result ownership.
3. Runtime resource policies that can be lowered for untrusted input. A larger
   representation ceiling must not silently reserve its maximum size on open.
4. Tests below/at/above relevant logical boundaries, malformed lengths and counts,
   allocation/I/O rejection and recovery behavior. Huge representational ceilings
   need sparse/model/codec boundary evidence with explicit assumptions; bounded
   practical campaigns report their actual physical dataset sizes separately.
5. No hidden cross-limit assertion: columns, rows, cell counts, value sizes,
   statement nodes and snapshot/result byte caps must be checked together.

Increasing a constant supplies none of the missing storage, memory or recovery
properties. A higher column count can be accepted within the existing prototype
envelope while its global cell/snapshot limits remain open capacity gaps.

## Performance acceptance

The minimum objective is parity on a reviewed workload matrix; the stretch is at
least `5x` on each explicitly named accepted workload. Define latency speedup as
`reference duration / GlifiStore duration`; a value below one is a GlifiStore
regression. Do not average away regressions or extrapolate one
aggregate scan to every SQL workload.

The matrix must eventually cover point reads, range scans, full scans, aggregates,
batched insertion, single-row commits, updates/deletes, mixed readers/writers,
reopen/recovery and datasets both below and above available RAM. Index and
prepared-statement differences must be explicit rather than suppressed to obtain
a favorable result. Include storage growth/write traffic, memory and tail latency
where the workload requires them.

Hold data, results, isolation requirements, transaction batching, synchronization,
hardware, filesystem and compiler conditions fixed or document the mismatch.
Correctness, recovery and durability cannot be weakened to obtain the target.
Memory and persistent comparisons are distinct populations. Raw timings,
environment and failed correctness checks must be retained. Performance claims
require optimized uninstrumented builds and a campaign sufficient to characterize
uncertainty; sanitizer timings remain correctness diagnostics.

The first [comparison model](models/reference-comparison.md) covers only bounded
two-column bulk insertion and exact integer aggregation. It supplies a baseline
instrument and measurements; it is not the complete performance acceptance matrix.
The comparison dependency is optional and is not part of the database runtime.

The [comprehensive native campaign](models/native-reference-campaign.md)
extends that instrument with measured serial latency distributions, durable
single and batched mutations, ordered and nonindexed reads, grouped and
multi-relation workloads, variable TEXT, concurrent clients, and process-exit
recovery. Its partitioned large-value profile records the verified logical
payload and the observed process residency. The [comparative results](../development/reference-comparison.md)
specify the actual populations and native counters. Device-level traffic,
whole-system energy, physical power-loss behavior and audited industry
benchmark compliance retain separate obligations.

The reference engine's synchronous, fullfsync and WAL checkpoint contracts must
be considered when interpreting file-mode comparisons. Requesting settings
and reading them back does not qualify equivalent physical power-loss behavior.

## Architecture and staged delivery

1. Establish an executable reference comparison and reviewed limit matrix. Remove
   independently addressable small ceilings with boundary evidence; the first
   column milestone is 10000, subject to the current aggregate resource limits.
2. Replace full-catalog resident snapshots/serialization as the capacity boundary
   with transactional paged records, lazy catalog access, overflow values and a
   bounded integrated buffer manager. Preserve one catalog and commit authority.
3. Add record visibility/reclamation, indexes and streaming/spilling operators,
   using the selected SQL:2023 semantics and explicit supported-feature tracking.
4. Expand practical capacity campaigns and fair comparative workloads
   incrementally;
   promote only the evidenced envelopes and workload-specific speedups.

External APIs, file bytes, extensions and permissive dialect rules are not
automatically GlifiStore compatibility commitments.
[SQL:2023 conformance](sql-conformance.md) remains the selected semantic baseline; common capabilities require their own
requirements and tests. Full functional compatibility needs an explicit feature
inventory and semantic mapping, beyond these capacity/performance targets.

All new persistence/commit/snapshot/recovery contracts require a prior operational
model, ADR and updated traceability. Current incomplete SQL, indexes, background
consolidation, durability qualification and assurance gates remain open until their
own evidence supports closure. These targets confer no certification or DAL.
