# Native temporal and exact numeric SQL verification

The local build used macOS 27.2.1 (26B131), Apple M4 arm64, Apple Clang
21.0.0, SDK 27.2 and C++23. It used a detached worktree from
`019956947b262f27be0acfbf04b83e2da58e9a47` with the scalar changes applied.
[ADR 0034](../../../docs/adr/0034-sql-temporal-decimal-types.md) pins the old
and new wire identities.

- Parser witnesses check temporal literals and calendar bounds, civil
  TIMESTAMP, DECIMAL modifiers and cast shape. The existing approximate
  literal types and contextual identifier rules are exercised.
- Public SQL witnesses check typed parameter binding and result access,
  exact declared scale, negative epoch coordinates, decimal cancellation
  and SUM, nullable results, constraints, a rejected multi-row insert,
  pinned reads, parallel projection, consolidation, and file reopen.
- V2 witnesses cover unchanged golden bytes, corrupt scalar values,
  canonical typed records and updates in the opted-in paged catalog.
- Paged schema, row and index witnesses cover exact scalar bytes, corrupt
  tags and modifiers, overflow TEXT beside temporal scalars, signed key
  order and cross-scale decimal key ties. Offline conversion reopens an
  exact typed graph with DATE, TIMESTAMP and DECIMAL primary keys.

The native CLI smoke uses `:memory:` with the following input.

```sql
CREATE TABLE scalars (d DATE, ts TIMESTAMP, n DECIMAL(8,2));
INSERT INTO scalars VALUES (DATE '1969-12-31', TIMESTAMP '1969-12-31 23:59:59.999999', CAST('12.30' AS DECIMAL(8,2)));
SELECT d, ts, n FROM scalars;
```

The [CLI output](typed-cli.log) retains the civil timestamp and the exact
two-digit decimal scale.

Integration checks identified the policy inventory's new parameter overload,
the obsolete DECIMAL deferral fixture and a corruption witness whose
replacement byte still described a valid timestamp. The inventory, fixture
and out-of-range timestamp witness were updated to check the selected contracts.

`scripts/dev.sh format` and `scripts/dev.sh format-check` used clang-format
21.1.8. `scripts/dev.sh verify` passed [64 ASan/UBSan tests](asan-ubsan.log)
and the [installed consumer](installed-consumer.log).
`scripts/dev.sh races` passed [11 ThreadSanitizer tests](tsan.log).
