# V3 private encounter-order preservation

This refines [private paged SQL](v3-private-paged-sql.md) at the successful
candidate validation callback. For a strict key sequence in RowId encounter
order, identity and stable subsequence preserve strictness under the same
typed comparator. Key members are non-null by schema and reached-row checks.
The private sink and its source share one admitted schema throughout.

## Transitions and diagnostics

* Require an unchanged native table with an encounter-order witness for its
  composite key from that exact checkpoint, or an already admitted complete
  private table whose order is strict. Sparse histories, reconstructed
  locators, sorted tapes and absent witnesses retain the ordinary proof.
* Finish the original parameter, binder, predicate, expression, row extent
  and private append work. The original validator remains at the same
  settlement position and never runs after a failed append.
* A DELETE emits an ordered subsequence. An UPDATE emits the old keys in
  encounter order when it reaches no matching row or its successfully bound
  assignment names exclude every key column. For a bounded one- or two-member
  key compare the actual names by the binder's exact string equality.
  Predicates and right-hand sides can read any admitted column.
* Transfer only strict encounter order to the complete staged candidate.
  INSERT, wider affected UPDATEs, key assignments and unproved bases use the
  ordinary full verifier. Keep the candidate geometry, accounting, publication
  and rollback rules. A failed operation cannot transfer a speculative proof.
  No advisory index cardinality or negative probe establishes this witness.

## Cost and checks

For R input records, B visited bytes, A assigned targets and L total
assignment-name bytes, retain the ordinary O(R + B) source and sink work
plus SQL evaluation. Admission takes O(1 + A + L) time and constant space
even for long common prefixes. It removes one complete private spool replay
and its per-key materialization. A declined proof adds that bounded name
check before ordinary key validation. Unchanged scratch frames are still
checked when a later operation reaches them. The original V3 validation
order governs every source read and admitted private transfer. The waived
private replay cannot inject a new scratch read error.

Exercise a reopened ordered composite table, reversed declared ordinals,
payload-only changes, subsequent private edits, deletes, an attempted key
collision after a successful private edit and statement rollback. An inverted
base or changed target must still reach ordinary uniqueness admission.

## Checked pair leaf prefix [I]

This refines the successful successor step under the
[pair index model](v3-pair-index-refinement.md). The reader borrows an open
immutable index view, a starting ordinal and a synchronous total coordinate
reader over an admitted private run. Accept only a leaf with a pair binding,
a wholly contained slot range and nonwrapping consecutive RowIds. Every
other shape returns an empty prefix before invoking the reader.

The page opener already proved contiguous slots followed by contiguous
16-byte keys in declaration order. Decode each coordinate as a little-endian
word and compare its bits with the corresponding signed coordinate. Equality
of both words and the exact slot RowId is equivalent to ordinary typed
lookup for each element of this strictly ordered leaf. Stop at the first
difference. Only the caller settles the logical budget and advances its
observation, which can accept a shorter prefix. An inversion cannot restore
global coverage. A mismatch resumes ordinary lookup at the first unaccepted
row, leaving corruption and limit precedence observable.

For P admitted candidates the comparison inspects at most P keys and P
identities with constant extra storage and no further I/O. Empty or declined
ranges take constant time. No representation escapes its borrowed page.
Exercise first and last mismatches, page boundaries, signed extremes,
wrong identities and exact or one-short budgets against scalar lookup.
