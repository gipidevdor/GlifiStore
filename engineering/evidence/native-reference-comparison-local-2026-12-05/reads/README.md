# Warm reads and analytics

The native Release probe seeds equivalent logical data in one keyed table and
two unindexed row tables. Each table contains the named population of rows,
from 1,000 to 100,000. The file samples begin after setup and an empty journal
check and use the same open connection as setup. They measure warm file reads.
The memory samples use each engine's in-memory database.

## Reproduction

Build and run the complete campaign using the [reproduction script](../reproduce.sh).
Run the read probe by itself using the same Release libraries and isolated
scratch paths when reproducing this population separately.

The runner samples 1,000, 50,000 and 100,000 rows per table in memory and 1,000
and 100,000 in files. It alternates engine process order and balances which
reference API form runs first within a process. The `--auto` switch adds a
separate GlifiStore automatic-worker control at 100,000 rows in memory. The
matched comparison configures one participant for GlifiStore and disables
auxiliary workers for the reference. The probe and runner check the reference
identity and session settings and record them for each process.

## Workloads and oracles

| Workload | Result and measured operation |
| --- | --- |
| Point hit and miss | Exact primary-key probe with 16 rotating bound keys per case |
| Ordered range | Sixteen exact key/value rows with 16 rotating lower bounds |
| Filtered count | Integer comparison and aggregate with 16 rotating bounds |
| Unindexed top 16 | Descending value and ascending id with a checked tie order |
| Count, sum, min and max | Row count and exact sum, minimum and maximum of nullable integers |
| Group by and having | Counts and sums with a checked threshold and ordering |
| Distinct | Ordered nullable integers and text with explicit NULL placement |
| Text equality | Bound text and an exact count |
| ASCII and Unicode LIKE | Bound patterns and exact counts with checked case-sensitive and scalar wildcard behavior |
| Calendar text range | Ordered ISO date text compared with bound limits and checked by independently enumerating fixture dates |
| Conditional rows | A nullable condition, an IN list, a CASE expression and an ordered 16-row window |
| Owning text rows | Up to 2,048 exact integer, text and NULL rows |

Deterministic fixture formulas produce the expected column labels, row count,
ordered values and types independently of the two databases. The probe verifies
every input before measurement and every timed result outside its timed region.
Both public paths return owned labels and rows. The timed interval includes the
query call, bind or reset as applicable, and result construction. Fixture setup,
validation, result destruction and plans are outside the timed interval.

GlifiStore uses its public SQL-bytes entry point and can reuse the engine's
internal parse cache. The reference fresh API prepares and finalizes each call.
Its reused API prepares once per case and resets and rebinds within each call.
The prepared variant records both warmup and measured automatic recompilations.
Both reference API forms use the same configured connection.

## Evidence

- [`paired.jsonl`](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/reads/paired.jsonl) contains both process observations per pair, including
  identity, row population, run order, iteration counts, elapsed nanoseconds and
  exact result digests.
- [`summary.csv`](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/reads/summary.csv) contains the minimum, median and maximum per-operation
  durations over process observations. The paired ratio divides each variant's
  duration by the matched serial GlifiStore duration in its pair before taking
  the median.
- [`peak.csv`](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/reads/peak.csv) contains process peak RSS in bytes, including setup and all cases.
  The reference process peak covers both reference API variants together.
- [`plans.jsonl`](https://github.com/gipidevdor/GlifiStore/blob/75921210afc332481c7781d1dc782163900d274a/engineering/evidence/native-reference-comparison-local-2026-12-05/reads/plans.jsonl) contains the reference's plan details for each workload with
  the first representative binding. The plans are gathered separately after
  timing. A representative plan can establish path differences for these
  bindings and shapes.

Calendar text range uses a common sortable text representation. Typed decimal,
date, time, timestamp, interval and named-zone behavior have separate native
correctness coverage in `scalar`, `property` and
`sql_logic_glifistore_exact_scalars_windows_slt`. The common SQL logic corpus
covers further shared conditional and relational cases, including
`common/conditional-relations.slt`, with both engine runners. Joins, query
composition and richer window semantics remain outside the bounded single-table
implementation described in the SQL conformance profile. Cold opens,
durability, background consolidation, writes and per-case allocation peaks
require separate observations.
