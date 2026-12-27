# SQL logic verification — operational model

Status: **[I] implemented with bounded local verification**, specified and reviewed before code on 2026-11-29. Scope:
`GFS-SQL-VERIFY-001`, `GFS-SQL-001`, `GFS-HAZ-003` and `GFS-HAZ-004`.

The test-only C++23 runner owns a bounded input script, parsed records and one
independent in-memory database per input file. The optional reference adapter
owns a separate connection and prepared statements using RAII. It never
becomes part of the GlifiStore runtime, persistence format or transaction authority.
The runner executes one reference connection at a time. The reference process
temporarily installs a 64 MiB hard reference heap limit, restoring the previous
limit after all owned reference resources are destroyed. The main database also
has a 64 MiB page budget. Initialize `temp_store=MEMORY` before the authorizer;
deny PRAGMA, ATTACH/DETACH, explicit TEMP schema creation/drop and authorizer
access to the temp database. Profile denial and resource failures are runner
failures and cannot satisfy an expected SQL error. These controls do not claim a
64 MiB whole-process bound for GlifiStore, standard containers or OS services.

States are `Unread`, `Parsed`, `Executing`, `Passed`, `Failed` and `Rejected`.
`Unread -> Parsed` requires a recognized, completely parsed SLT subset and checked
input/record/value bounds; malformed, unsupported or excessive input is `Rejected`
with nonzero process status. No records execute before parsing succeeds.
Each record executes once in source order. Statement success/error expectations
and query shape/values are checked; mismatches are `Failed`. Unknown directives,
unsupported SQL and setup failures are not silently counted as passes or skips.

Query comparison preserves row cardinality, column positions, NULL and duplicate
rows. `rowsort` sorts whole rows; `nosort` preserves the explicit expected order.
Explicit `valuesort` instead sorts flattened cells and deliberately relaxes
row/column association while still checking column count and total cardinality.
SLT integer/real/text canonicalization must be specified and tested, including
finite numeric formatting, empty text, whitespace and type rejection. Read-only
query execution must reject write statements. Bounds include script bytes,
record count, SQL bytes, cells and diagnostic output; CTest supplies the process
timeout. Reference work is additionally bounded through its progress handler.

A script finishes `Passed` only if every applicable record was checked and at
least one query or statement executed. Optional engine conditions must be
explicitly counted and may not hide an empty campaign. Files that use an
unimplemented directive fail closed. Source corpus selection/exclusions and
licenses are maintained in a provenance manifest separate from execution.

Verification must test the runner with incorrect expected values, wrong column
counts, duplicates, NULLs, sort modes, malformed input, unsupported directives,
empty inputs and error expectations. Corpus tests use independently reviewed
expected results; optional differential execution compares the common supported
SQL semantics only. The reference dialect does not override the SQL:2023
contract.

## Input admission and record ownership

The parser first checks byte length and NUL, then admits physical lines and
counts nonempty records over the same immutable script. Ignore comments
after checking physical line limits. Blank lines close the preceding
nonempty record. A record beyond the limit closed by a blank line reports
that line. A final unterminated record beyond the limit reports the
script-level record bound. Physical bounds take precedence over a malformed
directive in an earlier record.

After admission, the parser reads one noncomment line at a time as a source
view. A blank line ends the current record. The parser retains owned SQL,
result shape, and expected cells for each completed record. Directive
tokenization needs at most five bounded views and one excess-word
indication. A query label borrows its original token only during parsing.
The label map stores the index of its first completed record and checks
subsequent occurrences against that record's owned expected cells. It does
not copy the first expected cells or outlive the input.

CLI selectors and condition operands use case-insensitive ASCII matching
at admission. Preserve the upstream name as an alias at that boundary, and
report the canonical generic name during execution. Store a mask of the two
supported engines in the parsed record. Every condition counts toward the
existing limit, including one that changes no mask bits. An unknown
`skipif` excludes neither engine. An unknown `onlyif` excludes both.
`both` is a CLI selection and does not name one engine in a script
condition. Dual execution retains GlifiStore-before-reference order.

For `B` script bytes and `R` records,
input admission and the record pass together take `O(B)` work before
label lookup and comparison. A label lookup takes `O(log R)` comparisons
of names bounded to 128 bytes, and cell equality costs at most work
proportional to a repeated record's bytes. Parser scratch space is `O(R)`
label entries with constant cursor and directive storage, in addition to
the owned parsed results. Rejections never begin execution. Verify
competing physical and directive errors, recognized and unknown conditions,
and matching and conflicting labels, including nonadjacent repetitions.

Separate native tests cover concurrent writers, snapshots, commit outcomes and
reopen. SQL logic results do not establish locking, recovery, performance,
durability, structural coverage or certification. Corpus provenance alone does
not establish correctness of expected outcomes or of this runner.

Pre-implementation design review: coordinator and runner worker reviewed full
parsing before execution, exact shape, sort modes, conditions, all-skipped/empty
campaign rejection, reference ownership and progress limits. Canonical SLT real
formatting to three decimals and text control-byte/empty-string substitutions
lose distinctions; native typed/precision tests remain necessary. This review
is not qualified independent verification.
