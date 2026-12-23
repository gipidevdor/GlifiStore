# ADR 0095 — V3 bounded BIGINT pair primary index

## Decision

Use the existing primary-index page tree for the two-member nonnullable BIGINT
compound-key domain defined by [the operational model](../spec/models/v3-bigint-pair-primary-index.md).
A new explicit node mode binds a fixed-width tuple to the existing table, schema
and generation. The row directory remains the sole row locator. All supported
logical replacements publish the index atomically with the directory. Physical
layout changes retain key identity. Legacy compound schemas without a tree remain
readable through their checked uniqueness route until a logical replacement.

## Consequences

The new mode provides checked physical traversal and exact pair lookup without
a separate ownership structure. Its fixed width reduces per-key variable extent
handling. Older readers reject this mode. Incremental composite mutation, prefix
and range planning, additional tuple domains and separately declared secondary
indexes require further design and qualification. Full logical replacement and
absence verification retain their current worst-case cost.

## Native qualification scope

The accepted paired Release campaign covers 1,000, 10,000 and 100,000 rows
with three nonnullable BIGINT columns. Each observation checks every cell
of the final relation independently. At 100,000 rows, the median successful
point lookup falls from 37.069 ms to 27.417 µs, while the reference measures
7.000 µs. A missing trailing coordinate still requires an authoritative
scan and measures 12.608 ms. The candidate's loaded file is 8.500 MiB,
compared with 5.797 MiB previously and 2.875 MiB for the reference. The
observed RSS is 14.141 MiB, compared with 13.984 MiB previously.

The larger physical keys add write and persistence work. The candidate's
100,000-row load measures 100.960 ms, compared with 87.545 ms previously.
Its key-changing UPDATE preparation measures 112.527 ms, compared with
83.816 ms previously. These results establish exact-hit acceleration for
the measured admitted shapes and identify the remaining costs of canonical
rebuilds and unproved absence. Qualification remains open for incremental
tuple mutations, wider tuple domains, prefix and range strategies and
secondary indexes. [Accepted native observations and controls](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-results.md).
