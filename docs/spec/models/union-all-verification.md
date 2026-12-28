# Binary UNION ALL integration obligations

Refines GFS-SQL-001 and GFS-TX-001 under the
[root grammar](union-all-syntax.md) and [statement snapshot](insert-select-snapshot.md).
Exercise ordinary memory and paged SQL owners using the same public calls in
`tests/engine_tests.cpp`. Retain each first failure and the resulting state.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Two root operands | Bind independent projections of equal width and equal typed domains, accepting untyped NULL alongside a known type. | First block supplies labels. Check width and type on empty operands too. A mismatch fails as invalid argument. |
| Prepared statement, both branches have markers | Bind in lexical order, execute a join and consume both the owning and paginated output. | First operand followed by second, preserving duplicates and encounter order. Exact typed cells and complete exhaustion for every reader. |
| WITH prefix, single-use definitions | Consume each reference exactly once across both inputs. Apply lexical marker order independently of visit order. | Both answer segments use the ordinary derived scopes. A transaction publishing a copy retains both dependencies. |
| Bound explanation | Walk the root and inspect direct children by parent identity. | Root step 0 with NULL parent, operator UNION ALL, zero keys and append detail. Exactly two SELECT children. |
| Invalid second operand or missing parameter | Reject before exposing an answer or mutation. | No partial page reader or appended prefix, and ordinary target content survives. |
| Two individually fitting results exceed a shared cap | Project 224 squared rows twice, then 32 one-MiB values twice. Run owned and paged forms. | The composite fails with the normal row or byte limit. Zero prefix reaches a caller, no lost read lane, and subsequent statements still see the initial input. |
| INSERT from the bag | Stage the concatenated rows against the ordinary transaction view. Observe both sources, including the second alone. | Full affected count, unchanged pre-statement self-read and conflict on competing publication in the right input. No leaked prefix after conflict. |
| Root ordering, OFFSET, FETCH or third operand | Reject during syntax admission. | No accepted prefix or mutation. |

Use explicit typed values as the oracle, including duplicate boundaries and
NULLs. Compare both owners, rollback, competing transactions and file reopen.
For L and R rows and B combined answer bytes the oracle retains O(L + R + B)
space and checks each row once per API route. The bounded fixtures add only
ordinary catalog, statement and commit work, including any repeated successful
prefix of a later failed invocation. Native verification is pending.
