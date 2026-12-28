# UNION ALL on one pinned owner [I]

Implements GFS-SQL-001 and GFS-TX-001 for the [binary grammar](union-all-syntax.md).
Combine [relational binding](relational-joins.md), [owning pages](v3-paged-statement-results.md),
the [INSERT view](insert-select-snapshot.md) and [verification](union-all-verification.md).
A [WITH list](single-use-common-table.md) may precede the binary expression.
Move each named definition into its single reference in either arm or in
a later definition before the ordinary derived binding. Keep parameter
positions in lexical order across the definitions and both arms.
Both ordinary blocks are roots. The second handle belongs to the first syntax
owner. No subquery, derived block or third arm acquires set semantics.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Root with a right operand | Observe the complete left query tree and then the right, including every dependency. Use the same admission, pinned catalog or epoch, private overlay and positional cells. | Two ordinary binder scopes, one statement budget, one ordered parameter count and one retained snapshot. |
| Binding | Describe both operands in lexical order before either generates rows. Bind projections in the ordinary prepared block. Require matching degree and equal inferred types at every position, permitting untyped NULL on either side. | First binding error or checked output type compatibility, including for empty operands. No implicit promotion. |
| Plan requested | Check marker count and emit a UNION ALL node with two bound SELECT children. | No operand execution. |
| Evaluation | Execute the complete left block, then the right, with one shared work counter and result receiver. Preserve ordinary DISTINCT, projection order, operator debit, and first reached failure inside each input. | At each output append check the combined row, cell and byte limits before storage. Duplicates and NULLs retain their positions. The first block supplies all labels. |
| Final marker check and owner transfer | A failure unwinds the entire receiver. Otherwise detach the owning vector or sequential private pages using normal completion. | Return the whole bag in observed branch order, or stage it once under INSERT. No partial result on late failure. |

Use the same relational read gate and cursor materialization authority on
both sides. A writer may publish between visits without affecting any
second lookup or the name set. Capture no mutable binder in an AST, program
or answer. The output adapter moves each already checked row exactly once
and never lends its answer to an input. Record row degree even on zero rows.
Maintain the second source's constants, expressions, aliases and captures
separately. Bind errors precede value errors. Equal values are never compared
by the concatenation. There is no global ordering contract without ORDER BY.

Each operand counts its own staged prefix from zero. On the direct streaming
route subtract the receiver's immutable entry size when consulting the local
quota. Every actual receiver append then checks the combined extent. Even
after a full left operand, bind the right block and evaluate the first right
projection before applying the combined cap. This preserves first failure
between direct and private DISTINCT output. No row already issued to this
private receiver can be removed or reordered by a later block.

For operand binding and execution costs L and R, width W and emitted cells C
and bytes B, ordinary work plus O(W+C+B) covers domain checks, accounting and
sequential answer transfer. There is no pair product at this boundary. Retain
both bound plans and any ordinarily shared operand materializations within
their admission budgets. Output takes O(rows+C+B) for an owning answer or
the ordinary bounded sequential page spool plus its checked I/O. Use constant
extra counters and O(W) type storage. No second result vector, spool reread,
sort, duplicate index or speculative retry is needed for combination. Rejection
can consume both full operator costs, including ordinary speculative routes,
private I/O, spill and cleanup. This remains a fixed single append node with
two children. The scalar single-source shortcuts can decline in favor of the
ordinary relational reader and pay its full materialization costs.
