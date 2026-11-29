# ADR 0010: Set explicit capacity and performance targets

- Status: accepted product direction; implementation and acceptance largely open
- Date: 2026-11-29
- Authority: maintainer direction to meet the external baseline, with fivefold
  capacity and performance stretch targets
- Requirements: GFS-REFERENCE-001, GFS-REFERENCE-BENCH-001, GFS-MACOS-001, GFS-OPT-001
- Related: ADR 0002 SQL:2023 semantics, ADR 0004 prior operational models,
  ADR 0007 macOS-first portable boundaries

## Context

The prototype's fixed table, column, row, cell, text and catalog/result byte caps
are resource guards for its current resident data structures. They are far below
the intended product's capacity. Removing a guard or multiplying it does not make
the whole-catalog memory, persistence and execution paths scale safely.

The maintainer has selected a minimum capability/capacity profile and a fivefold
stretch that includes performance. The independent reference distinguishes
compiled defaults, configurable ceilings, theoretical limits, actual filesystem
limits and workload-dependent performance. Treating these as one number would
hide material design and verification gaps.

## Decision

Use the [capacity and performance specification](../spec/capacity-performance-targets.md)
to record exact reference units, applicable defaults/ceilings and the acceptance
interpretation.
Keep four independent facts in evidence: current admitted implementation limits,
actually tested envelope, representational ceiling and unimplemented target.

Full capacity parity addresses the reference profile's applicable configurable
ceilings as well as its defaults. Fivefold practical profiles are stretch goals, not
automatic fivefold claims against every theoretical maximum. For example, 10000
columns are five times the reference default of 2000, while still below the
configurable ceiling of 32767. A theoretical row-space count cannot be multiplied
past its chosen identifier representation without a new design.

Define performance targets per workload and declared conditions. The minimum is
parity on the reviewed acceptance matrix; the stretch is a measured ratio of at
least five on each specifically claimed workload. Preserve correctness, isolation
and synchronization requirements. Do not present one favorable query or a median
over mixed workloads as proof that the engine is universally five times faster.

Introduce an optional C++23 comparison executable under a
[prior reviewed model](../spec/models/reference-comparison.md). Its initial bounded
bulk insert and aggregate cases establish executable baselines. The external
library belongs only to this reference tool, not to the GlifiStore database
runtime. A later campaign extends the matrix to indexes, larger-than-RAM data and
concurrency.

Incremental changes may safely raise an isolated ceiling within the existing
global envelope. Larger capacities require integrated transactional pages,
bounded caches, overflow storage, lazy catalog access and streaming/spilling
execution instead of unlimited whole-database ownership. Those architectural
changes require their own models, ADRs, compatibility decisions and fault evidence.

## Alternatives and consequences

Keeping current hardcoded caps as product limits conflicts with the requested
direction. Raising every cap immediately would expose unchecked aggregate memory,
recursive parsing and persistent length/offset assumptions. Claiming capacity
parity from addressable integer widths would confuse representability with usable
capacity.
The selected staged approach retains explicit safety guards while making every
remaining shortfall visible and testable.

Benchmarking normal API paths may show substantial GlifiStore regressions; those
results must remain visible. The complete matrix and high-capacity campaigns need
additional storage/time budgets and hardware-specific evidence. The first tool
does not imply those campaigns have run or that their thresholds were achieved.

## Compatibility and verification

This ADR itself changes no database bytes, commit/recovery ordering, SQL behavior
or public API. SQL:2023 remains the semantic baseline; the reference comparison
does not promise external file-format or C-API compatibility. Individual runtime
changes identify their own contracts.

Trace requirements and open targets in `engineering/project.json`, retain exact
reference sources and raw comparison observations, and distinguish instrumented
correctness from uninstrumented performance runs. Existing product/release gates
remain open. Physical durability, independent verification, tool qualification,
DAL assignment and certification are not established by this decision.
