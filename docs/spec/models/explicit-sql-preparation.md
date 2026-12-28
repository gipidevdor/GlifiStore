# Explicit immutable SQL preparation [I]

Refines GFS-SQL-001, GFS-TX-001 and the
[ordinary syntax lifetime](parser-token-text.md). Decision [0114](../../adr/0114-explicit-sql-preparation.md).
The native handle retains a single parser result. No SQL identifier can
refer to it and no database key or registry accompanies it.

| State and guard | Action | Next outcome |
| --- | --- | --- |
| Moved or poisoned owner at prepare | Perform ordinary health admission before parsing. | Closed or indeterminate under the existing owner rules. |
| Healthy owner, borrowed SQL | Lex and parse one complete statement under all ordinary limits, including the optional final terminator. Keep the parser's positional counter only on complete success. | First parser error or one independently owned immutable syntax object. Owner allocation failure returns limit. |
| Ready | Copy, move or destroy handles through immutable shared ownership. A moved source has no program. | No database lifetime, reader credit, binding or retained epoch. |
| Existing execution boundary | Bind typed arguments in ordinary order. Admit the database or private transaction and result storage at the same boundaries as text. Use the retained syntax instead of the lexer, thread cache or parser. Reject empty programs as closed. Reject a mutation on a SELECT-only interface before private evaluation. | Continue into ordinary snapshot selection, observation, checked work, staging, delivery and publication. |
| Statement succeeds or fails | Keep normal row ownership, first reached failure, conflict and transaction lifetime. | Program remains reusable with new values, another transaction or a different schema. |

Input bytes and token views are borrowed only during preparation. The
parser owns every stored identifier, literal and nested block. References
to syntax survive through the synchronous invocation and any joined
workers. Caller-held programs may be shared for concurrent const use.
Assignment, movement or destruction of that same handle must be serialized
against its borrows. Each invocation has independent parameters and binding
state. Positional count excludes quoted text and comments. Never reject
a call early using this count. Statement errors can precede a count mismatch.

For B admitted bytes, P marker occurrences and A bytes of owning syntax,
retain O(A) space per independent preparation, O(1) per copy. Count markers
while parsing under its ordinary grammar and allocation bounds. A prepared
dispatch adds O(1) time and space and no file access. It avoids subsequent
parsing even outside cache admission. Binding and evaluation, including
fallback, page traffic and waiting keep their full ordinary costs.
Declined preparation never starts SQL work. There is no retry or plan cache.
No schema version, file encoding, recovery mode or commit authority changes.

Check both storage owners, lost source buffers, changed schema, repeated
binding, SELECT guard, private rollback, old snapshots, inactive handles,
reopen, page consumption after statement release, concurrent reads, lexical
error offsets and allocation failure. No performance qualification is implied.
