# Parallel write predicate preparation

- Requirements GFS-SQL-001, GFS-PARALLEL-001 and GFS-TX-001
- Authorities [private mutation input](borrowed-select-input.md), [parallel engine admission](parallel-engine-admission.md) and [concurrency v1](../concurrency-v1.md)

## Owners and states

`Q = {Bound, Preparing, Joined, Settling, Validated, Rejected}` and
`Q0 = {Bound}`. The statement caller owns an unpublished catalog candidate.
It borrows its ordered base and delta while preparing the matches. Workers
read a checked, total scalar predicate and write disjoint words of a private
mask. The caller retains the candidate and the mask through synchronous
acknowledgment. Each published older generation keeps its own row owner.

| Source and guard | Action and successor |
| --- | --- |
| `Bound`, targets and predicate bind through ordinary SQL | Check the combined row extent and choose preparation or the existing serial scan. Scalar and composite point routes precede this step. |
| `Preparing`, write preparation is enabled, multiple participants are available, and the threshold and row cap admit the extent | Recognize direct column NULL tests, BOOLEAN truth tests, and an ordinary or null-safe comparison between one column and one checked literal or parameter. Settle comparison direction and domain once. Use validated nullability and BIGINT bounds to bypass constant tests. Other shapes use the existing scan. |
| `Preparing`, a total predicate still requires reading rows | Acquire the shared executor. Divide ceiling `R / 64` mask words into at most four ranges per participant, with a maximum of 64 tasks. Each task reads only validated cells and initializes all words in its range. Enter `Joined` after successful acknowledgment. |
| `Preparing`, mask allocation or executor admission fails | Discard private mask data after any started callbacks have acknowledged completion. Evaluate through the serial scan. |
| `Joined` | Keep the read phase complete before a caller can detach a block or move an owning value. In `Settling`, charge the two or three original expression visits before each row's selection effect, followed by any TEXT debit from that row's original cell length. |
| `Settling`, UPDATE visits a selected row | Evaluate and coerce its right-hand sides in source order using the remaining statement work, then install the prepared replacements in its private row. Final row and key validation keep their checked order. |
| `Settling`, DELETE visits a row | Preserve survivor encounter order. Follow the existing geometry and checked installation contract. |
| `Settling` or `Validated`, a checked expression, extent or constraint fails | Reject the private candidate. The transaction's last successful state retains its row owners and exact diagnostics. |

## Bounds and refinement

Only direct bound leaf expressions enter the mask route. Same-domain values
follow the ordinary SQL scalar ordering, including typed numeric and temporal
coordinates. A BIGINT and DOUBLE pair uses the existing checked mixed
comparison. NULL tests and truth tests visit their column once and charge
two visits. Ordinary and null-safe comparisons visit both operands and
charge three visits. An ordinary comparison with NULL produces UNKNOWN.
Null-safe comparisons and truth tests retain their distinct NULL outcomes.
A test proven constant by NULL semantics or checked schema facts can settle
without worker tasks. Workers perform no expression evaluation, assignment,
constraint validation, work accounting or file I/O.
One active task owns a whole 64-bit word at a time, and unused tail bits stay
clear. Cancellation cannot release an input or mask before acknowledgment.

TEXT comparisons use the existing byte order. They charge one unit per 64
bytes of the shorter operand when both operands are present. A short key or
short declared column limit proves this debit is zero. Otherwise the caller
reads the current row's cell length before its effect, without storing a
per-row cost or copying text. Earlier row edits leave that cell unchanged.

For `R` rows and `B` total bytes of the shorter present TEXT operands, the
mask costs `8 ceil(R / 64)` bytes and the speculative traversal takes
`O(R + B)` work. The validated catalog extent bounds `B` by the stored bytes
of one TEXT column. The row cap bounds the mask at 125,000 bytes. A constant
predicate uses constant space and no scan. Failed speculation adds at most
one bounded traversal before serial execution. UPDATE can reject after a
shorter logical prefix even when workers already read the entire admitted
column. Its ordered debit and assignment sequencing preserve the first
error. Worker scheduling preserves catalog, transaction and persistence
contracts.

Check native and boxed rows, base/delta boundaries, signed extremes, mixed
numeric precision, nullable cells and truth values. Exercise TEXT byte order
and nonzero debits, partial mask words, zero matches, unsupported expressions,
threshold modes, and a pinned snapshot while preparing a later mutation.
Compare affected counts, first checked errors and exact rows with a single
participant. Exercise mask allocation failure and shared executor contention.
Qualify default admission with paired native Release observations and retain
the measured workload bounds.
