# Checked authoritative index absence and catalog admission

The cold authority remains the retained generation's row directory. A missing
primary key in an untrusted checked index can still be present on the last
live row. The first unproved negative point lookup therefore reaches the
entire directory on a valid absent key. Exact native first misses after
reopen, first misses on an eligible fresh construction, retained interval
hits, re-admission for writer preparation, individual mutation acknowledgement
and later checkpoint controls have separate measurement boundaries.

## State, ownership and diagnostics

The [cursor proof](../../../docs/spec/models/v3-row-cursor.md) and
[ordered absence model](../../../docs/spec/models/v3-pair-index-refinement.md)
admit two independent refinements. A checked immutable leaf's minimum,
maximum and birth can settle all per-slot table bounds under the exact
previous RowId, high-water mark and revision. If those bounds decline,
individual table checks run in the same visit order. One previously admitted
record PageRef is reusable only on the current active path of that frame.
Its ID and birth must both match. Readers continue to admit every reached
page, slot, complete carrier, key and record witness. A repeated address
does not bypass the owning row page's bytes or its locator comparison.

An unproved unary or ordered-pair fixed BIGINT miss visits native live row
locators synchronously and retains only one or two typed coordinates.
Every reached live row pays its complete ordinary canonical shape, byte and
page allowance, and tombstones still charge row visits. The visit skips
tombstones and refuses segment locators without a manifest before a row
payload is borrowed. A declined fixed carrier goes to the ordinary owning
decoder on its already checked slot. A payload failure, matching live tuple,
budget error or owning allocation failure remains in its encounter position.
Only successful completion of the authoritative scan and terminal locator
witness permits installing its gap under the original snapshot and budgets.
Reopened or different owners have no persistent permission to skip that scan.

The [reader fixture](../../../tests/paged_catalog_reader_tests.cpp) compares
native and step-callback misses at every small page and row boundary and
competing byte budgets across unary and reversed pair key declarations. Its
eight records include narrow, compact and ordinary carriers, inverted tuple
encounter order, omitted indexed tuples and malformed later payloads. The
[cursor fixture](../../../tests/paged_row_cursor_tests.cpp) preserves exact
visited prefixes under competing later table or address defects. Its nested
tree reuses the same record reference before replacing the active path with
a conflicting ancestor and admits no later failing-page read. Opening a
newer leaf can still admit older valid logical versions. No wire byte,
primary-key order, persisted negative authority or ownership horizon changes.

## Native controls and reproduction

The held call sites retain the preceding campaign's identical probe,
runner and link tool. Three consecutive boundaries run on fresh files
in separate processes with three interleaved triplets at 1k, 10k, 100k and
1M rows (108 observations). The schema contains three nonnullable BIGINT
columns and an ordered pair declared as (b,a). The independent oracle checks
every retained cell after reopen, including both mutations and the deleted
row. Measurements include fixture load, full checkpoint, setup, reopening,
32 successful probes, the first absent pair, three retained controls, durable
UPDATE and DELETE, peak RSS and attributed process writes. The canonical
first miss runs on the seed owner before close. A retained-checkpoint profile
independently rolls back an absent DELETE after the reopen controls and
requires identical persistent extent. Different boundaries may have different
cache and fixture histories; compare each within its own paired population.

Use the same exact prior and candidate worktrees and native Release builds
as the system campaign. The helper validates the native inventory both
before and after linking and timing and checks native archives, binaries and
included headers against their identities. The standalone retained verifier
replays the recorded runner and probe identities, raw observations, order
constraints, derived tables and paired statistics after temporary trees are
removed. Keep all other builds, tests and timings idle during the run.

```sh
bash "$evidence/cold-pair-reproduction.sh" "$iteration" "$evidence" prepare
bash "$evidence/cold-pair-reproduction.sh" "$iteration" "$evidence" run
bash "$evidence/cold-pair-reproduction.sh" "$iteration" "$evidence" verify
bash "$evidence/cold-pair-reproduction.sh" "$evidence" "$evidence" verify-retained
```

[Original reopen](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-results.md) · [Construction control](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-canonical-results.md) ·
[Retained checkpoint](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-retained-checkpoint-results.md) · [Link identity](pair-build-identity.json).
