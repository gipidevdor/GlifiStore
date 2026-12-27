# Native temporal precision, arithmetic and zone verification

The build used macOS 27.2.1 (26B131), Apple M4 arm64, Apple Clang 21.0.0,
SDK 27.2 and C++23. It used a detached worktree from
`4b20a3be1ef261df8da2787de67ec0ed3a6a5626` with the scalar and temporal
changes applied. macOS supplied time zone data version 2026f
(bundle 1.0), read from its installed `versions.plist`.
[Operational model](../../../docs/spec/models/temporal-operations.md)
[Wire format decision](../../../docs/adr/0036-temporal-column-modifiers.md)

- Parser witnesses exercise temporal precisions, qualified interval
  modifiers, contextual syntax and the named zone expression.
- Arithmetic witnesses cover month clamping, calendar limits, midnight
  wrap, signed differences, interval SUM, checked scaling and exact
  division, NULLs and rollback after a rejected multi-row insert.
- Named zone witnesses exercise Rome's seasonal offsets and transitions,
  Monrovia's historical seconds, Apia's skipped day and Lord Howe's
  half-hour overlap. Two simultaneous queries check independent bindings.
- Catalog and paged witnesses check exact independent descriptor bytes,
  reject malformed attributes and coordinates, and preserve legacy bytes.
  Offline import and a V2 reopen exercise the modifier constraints.

The CLI smoke wrote a file, closed it and reopened it for the SELECT.

```sql
CREATE TABLE events (id BIGINT PRIMARY KEY, ts TIMESTAMP(3) WITH TIME ZONE, elapsed INTERVAL MINUTE(2) TO SECOND(3));
INSERT INTO events VALUES (1, TIMESTAMP '2025-07-15 12:34:56.123' AT TIME ZONE 'Europe/Rome', INTERVAL '1:30.250' MINUTE TO SECOND);
SELECT ts, ts AT TIME ZONE 'Europe/Rome', elapsed * 2, DATE '2024-01-31' + INTERVAL '1' MONTH FROM events;
```

The [CLI output](typed-cli.log) matches all four expected values.
`scripts/dev.sh verify` passed [64 ASan/UBSan tests](asan-ubsan.log)
and the [installed consumer](installed-consumer.log).
`scripts/dev.sh races` passed [11 ThreadSanitizer tests](tsan.log).
Formatting used clang-format 21.1.8.
