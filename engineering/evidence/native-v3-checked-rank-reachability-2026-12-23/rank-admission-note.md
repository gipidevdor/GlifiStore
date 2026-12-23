# Rank campaign admission and exact oracle

The initial execution attempted to validate the complete million-row relation
with a single `query_pages` statement after the timed writes. Its preceding
native arm returned `query result exceeds row or cell limit`. The independent
reproduction is in [the admission diagnostic](rank-admission-1m-prior.log).
The timed database shape itself contains exactly 1,000,000 seeded rows, then
five erased stable identities. The result delivery bound is 100,000 rows per
statement. The incomplete invocation's progress log is retained solely to
explain the admission correction; it emitted no accepted raw campaign files.

The final probe checks the reopened relation through bounded disjoint key
intervals of at most 100,000 candidate rows, using the same sequential exact
cell oracle for both native revisions and the external reference. All timed
inputs and timing boundaries are unchanged. Both probe executables were
recompiled from the same corrected source against the individually attested
prior and candidate Release archives. All 45 observations were repeated and
verified. The independent Python validator recomputes the cardinality,
complete logical checksum and 42 summary entries.

This controls the result limit outside the measured operation, without
reducing the million-row mutation workload or its output oracle. The measured
profile is a warm row-backed nonnullable unary BIGINT primary-key equality or
bounded four-key interval with a variable-work replacement. Each operation
includes private preparation and durable commit plus checkpoint, with process
RSS and attributed I/O measured independently of the final result reads.
General secondary/composite indexing, ranked segment mutation, arbitrary
rank/select windows, and cold proof reconstruction beyond the admitted
catalog traversal are separate work.
