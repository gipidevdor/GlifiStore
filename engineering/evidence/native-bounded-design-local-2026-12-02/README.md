# Native review of algorithm and resource bounds

Control source is `8313d2e3eea3cd78dfa2559aefedeeca3f20eb91`.
The review covers SQL parsing and execution, catalog and pager validation,
native file and WAL handling, snapshot publication, scheduling, build tooling
and workflow permissions. The evidence is limited to the recorded native
paths and fixtures. Retained application snapshots and caller-supplied
callbacks are subject to the embedding application's resource and lifetime
contracts.

- [Immutable publication](publication/README.md) records exact outcomes and
  paired Release samples across sparse and dense protection sets.
- [Shared schema resolution](schema/README.md) records exact queries,
  failure order, schema installation cost and paired Release lookup results.
- [Catalog key checks](catalog/README.md) records exact codec round trips,
  disordered inputs and the process RSS cost of bounded probing.
- [Frontend and tooling model](../../../docs/spec/models/frontend-tooling.md)
  defines the grammar analysis worklist, fact budget and assurance stream limit.

| Reviewed boundary | Checked properties and remaining scope |
| --- | --- |
| SQL and typed execution | SQL input, token, expression and work budgets precede the corresponding traversals. Wide name resolution is logarithmic after shared schema installation. Generic DML still has hash membership independent of the catalog checker. ORDER BY still preserves the full comparison and work-charge path. |
| Catalog, indexes and recovery | The catalog preserves its first checked rejection and canonical bytes. Per-page validation admits geometry before slot access, and paged index height is guarded. Page-file allocation and buffer-pool lookup still have bounded linear scans in their maximum admitted capacity. |
| API, publication and scheduler | Review traced validation and prepare before durable mutation and publication, worker acknowledgement before borrowing ends, and hazard lifetime before reclaim. Measurements cover release after controlled protection and an independent race profile. |
| Verification tooling | The grammar compiler resolves nonterminal ordinals once, propagates only new FIRST/FOLLOW facts and caps their accounting weight. The metadata reader applies its byte limit to the opened stream. The assurance regression covers exact and excess sizes, partial reads and stream failure. |
| Build and publication | Checked pinned workflow actions, job timeouts, disabled persisted credentials and the separate deployment permissions. Filesystem permissions and path selection remain with the embedding application. |

[Grammar equivalence](grammar-equivalence.log) compares four generated headers
byte for byte with the control and checks the same four rejections. Reproduce
with `python3 check-grammar-equivalence.py CONTROL_COMPILER CANDIDATE_COMPILER
REPOSITORY/grammar/sql.ebnf` from this directory. The control compiler is built
on the stated revision with the native Release configuration.

Run `scripts/dev.sh verify` and `scripts/dev.sh races` under native macOS
with the pinned formatter and the test reference library installed.
Retained [ASan and UBSan tests](verify-tests.log),
[installed consumer](verify-consumer.log), [TSan tests](races-tests.log)
and [C++23 policy and generated artifacts](build-checks.log) record those checks.
Reconstruct the native sources for this campaign from the
[source patch retained by the next review](../native-algorithm-bounds-local-2026-12-02/control-source.patch)
and verify them with [the candidate manifest](SOURCE_SHA256SUMS).
