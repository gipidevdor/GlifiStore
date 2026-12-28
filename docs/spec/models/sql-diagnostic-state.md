# SQL diagnostic classification [I]

Refines GFS-SQLSTANDARD-001 and the [public operation result](../client-semantics-v1.md).
The caller supplies a reached category from a SQL operation. The projection
`sql::sqlstate(code)` is total. Its output is a borrowed five-byte code or
an empty optional. Neither statement evaluation nor transport invokes it.

| Input from the first failure | Projection | Next state |
| --- | --- | --- |
| Syntax rejection | 42601 | Keep the original offset and outcome. |
| Explicit unsupported feature | 0A000 | Preserve the reached refusal. |
| Ambiguous, owner-only or unknown code | Empty | Keep the complete native diagnosis. |

No string matching, message allocation, I/O, lock, owner or statement
mutation. Time and space are O(1). A discarded diagnostic under allocation
pressure cannot change the code. A projection must never determine whether
to replay an uncertain write. Native constraint failures include both data
shape and key errors. A generic class 23 would assign the wrong condition
to some of them. Preserve this distinction until individual sites carry
checked cause tags. Physical backup and file outcomes are outside SQL.

Check distinct parser outcomes, blank diagnostics, the allocation sweep,
unmapped resource failures and an unknown underlying value. Preserve the
existing error object layout, codes, binding order and transaction lifetime.
This limited projection has no independent standards qualification.
