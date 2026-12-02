# Exact SELECT refinements for a consolidated base

The control is Git revision `8313d2e3eea3cd78dfa2559aefedeeca3f20eb91`
plus the code recorded by the preceding native algorithm-bounds review.
The [source manifest](SOURCE_SHA256SUMS) identifies the changed candidate
paths. The local paired Release record carries the exact control patch,
both build identities, probe sources, raw accepted timings and reproduction
commands. The checkout retains the existing two registered timing campaigns.

- [Ordered BIGINT keys](../../../docs/spec/models/column-primary-key-select.md)
  documents the immutable ordered witness and the shared dense and ordered
  boundaries after consolidation and checked reopen.
- [Filtered BIGINT count](../../../docs/spec/models/filtered-bigint-count.md)
  documents the shared signed comparator selection and bounded reductions
  across the original delta and a complete consolidated base.
- [Exact BIGINT sum](../../../docs/spec/models/consolidated-bigint-sum.md)
  documents the integer prefix proof, nullable handling and unchanged ordered
  evaluation on uncertainty.
- [Consolidation traversal](../../../docs/spec/models/parallel-consolidation-ranges.md)
  documents the shared ordinal walk used by whole-column and split jobs.

The native correctness suite exercises exact projections and work charges,
ordered and sparse key boundaries, nullable counts, signed sum overflow and
budget precedence, pinned snapshots, mixed layouts, consolidation schedules,
checked reopen and canonical catalog bytes. The paired Release probes keep
one-participant, automatic, delta-only, small and file-setup populations
distinct. The native qualification remains scoped to the admitted shapes.

[ASan and UBSan](verify-tests.log) ·
[installed consumer](verify-consumer.log) · [TSan](races-tests.log)
