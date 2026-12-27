# Native fixed-offset, interval and decimal operation verification

The build used macOS 27.2.1 (26B131), Apple M4 arm64, Apple Clang 21.0.0,
SDK 27.2 and C++23. It used a detached worktree from
`4b20a3be1ef261df8da2787de67ec0ed3a6a5626` with both scalar changes applied.
[Operational model](../../../docs/spec/models/sql-scalar-completion.md)
[Wire format decision](../../../docs/adr/0035-sql-time-and-interval-encodings.md)

- Parser witnesses exercise numeric offsets, every admitted interval literal
  qualifier, canonical interval literal round trips and malformed input.
- SQL witnesses check typed arguments and owning result values, the fixed-width
  projection route, grouping and keys for equivalent offsets, exact interval
  identity, snapshot visibility and reopen of a paged V2 file.
- DECIMAL witnesses exercise products and quotients with wide intermediates,
  signed rounding ties, overflow, NULL, aggregates, exact casts and rollback
  on division by zero.
- Codec witnesses cover independent wire bytes, malformed coordinate ranges,
  canonical key ordering and unchanged legacy bytes. Offline conversion
  verifies each new family as a typed primary key.

The CLI smoke wrote a file, closed it, then queried it from a new owner.

```sql
CREATE TABLE events (
    t TIME, z TIME WITH TIME ZONE, ts TIMESTAMP WITH TIME ZONE,
    ym INTERVAL YEAR TO MONTH, dt INTERVAL DAY TO SECOND, n DECIMAL(8,3)
);
INSERT INTO events VALUES (
    TIME '23:59:59.999999', TIME '00:00:00+00:01',
    TIMESTAMP '1970-01-01 01:29:59.999999+01:30',
    INTERVAL '-14' MONTH, INTERVAL '25:01:01.000001' HOUR TO SECOND,
    CAST('-1.235' AS DECIMAL(8,3))
);
SELECT t, z, ts, ym, dt, ROUND(n,2), n * n, n / n FROM events;
```

The [CLI output](typed-cli.log) records the exact values. The native
`scripts/dev.sh verify` profile passed [64 ASan/UBSan tests](asan-ubsan.log)
and the [installed consumer](installed-consumer.log).
The `scripts/dev.sh races` profile passed [11 ThreadSanitizer tests](tsan.log).
Formatting used clang-format 21.1.8.
