# Packed BIGINT consolidation tiles

- Status [I] implemented and measured on native macOS arm64.
- Requirements GFS-HTAP-001 and GFS-OPT-001.
- Evidence [paired native runs](../../../engineering/evidence/native-v3-cross-paths-local-2026-12-12/README.md).
- Composition [consolidation](catalog-wide-consolidation.md),
  [dense columns](consolidated-bigint-columns.md) and
  [range scheduling](parallel-consolidation-ranges.md).

The logical transform emits each column in live row order. For a non-null
BIGINT column its summary consists of signed minimum and maximum, unsigned
modular sum, value presence and zero NULLs. A summary is the fold of its
values. The empty summary is the identity. Combining summaries over
disjoint intervals preserves these fields. SQL overflow checks retain
their own ordered-prefix rules.

| State and guard | Action | Result |
| --- | --- | --- |
| Admit | Bind one checked packed delta with no predecessor base and a dense non-null BIGINT schema. Require at least 4,096 live rows, at most 32 columns and at least two columns per admitted group. The default table schedule chooses at most four adjacent columns per job and keeps at least one group per admitted participant. | Short, narrow, mixed, incremental and catalog-wide inputs use their existing schedule. |
| Prepare | Each job allocates the same full column vectors as the per-column schedule. Allocation failure stays in the private candidate. | One owner for each destination column and summary. |
| Visit | Borrow an admitted run of live rows from one packed block. For each column in the group, copy its cells to the corresponding output interval, then summarize that initialized slice. Continue in increasing live ordinal order. | Exact same signed cells, bounds and NULL semantics as the ordinary visit. Gaps and short final tiles retain their original order. |
| Settle | Join all admitted callbacks through the existing executor. A busy result before dispatch takes the same jobs on the caller. | The existing consolidation owner installs the settled segments and binds the primary witness. The existing commit protocol decides publication. |

Jobs own disjoint columns for their entire invocation. Borrowed blocks remain
immutable through acknowledgement. Each job processes at most four full
columns, so its work is bounded by the admitted row count and width. A failed
allocation adds no published prefix. The logical operation preserves segment,
snapshot and first-error outcomes. In the admitted typed path there are no
recoverable per-cell conversions or SQL failures.

For `R` live rows, `C` columns, `B` visible block runs, `G` column
groups and `D` retained deletion runs, copying and summarizing is
`Θ(R C)` cell work. Block coordinate lookup contributes
`O(B G log(D + 1) + B G)`. The per-column traversal resolves
`O(B C log(D + 1) + B C)` work for those coordinates. Each summary reads its just-written tile, which
remains bounded by one packed run and the job's four columns. The
auxiliary span and summary pointers are constant per participant. Required
output remains `8 R C` bytes. The transform introduces no extra durable I/O.

Verify a signed wide table with a hole, a short final run, serial and
parallel schedules, an older pinned snapshot, and exact values and
summaries on a prior-build comparison.
