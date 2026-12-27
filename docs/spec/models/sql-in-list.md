# Scalar SQL IN lists

The pinned [SQL/Foundation BNF](../../../grammar/iso/sql-foundation-2023.bnf.xml)
defines the IN predicate and its explicit value list. This model covers the
scalar list under GFS-SQL-001 and GFS-MODEL-001.

## Contract [I]

The states are parse, bind, evaluate search value, evaluate list element,
compare, complete and reject. The statement owns the search expression
and a nonempty ordered list of scalar expressions. Execution borrows the
call's bindings and immutable row or group context. The same admission
applies in row, consolidated and mixed layouts, and in a private mutation
candidate. The mode is IN or NOT IN.

| From | Guard | Action and outcome |
| --- | --- | --- |
| Parse | A scalar expression is followed by IN or NOT IN and an explicit parenthesized list | Parse the list at comparison precedence. Its comma-separated scalar expressions may contain nested predicates. Each expression is owned once and contributes to the existing node, token and depth limits. IN remains contextual in identifier positions. |
| Parse | List is empty or malformed, or mixes scalar and row operands | Return the ordinary checked syntax outcome. A leading SELECT follows the [subquery model](sql-subqueries.md). |
| Bind | Search expression and list elements bind in source order | Use the engine's comparison domain for the first non-NULL-typed operand and each later non-NULL-typed operand. BIGINT and DOUBLE remain compatible with exact comparison. Return nullable Boolean. |
| Bind | Missing parameter, unknown name, aggregate in an invalid context or incompatible scalar type is reached | Return the ordinary first binding failure. A match in a particular row never bypasses binding of a later item. |
| Evaluate search value | The predicate visit and depth are admitted | Evaluate its search value once and retain the borrow or its owned scratch while visiting the list. |
| Evaluate list element | Another element exists | Evaluate that element exactly once, in source order. Compare a non-NULL pair using the existing scalar comparator and its work charge. Record whether any comparison is equal and whether any comparison is unknown. A previous equal result does not skip evaluation of a later element. |
| Complete | At least one comparison was equal | IN returns TRUE. NOT IN returns FALSE. |
| Complete | No comparison was equal and at least one was unknown | Both forms return NULL. |
| Complete | Every comparison was unequal | IN returns FALSE. NOT IN returns TRUE. |
| Reject | An admitted expression, type, work or resource check fails | Report the first reached failure. Existing statement rejection discards private candidate rows and partial output. |

The binder visits each operand once. A common domain can be checked against one
non-NULL type because the supported compatibility classes have only one mixed
class, BIGINT with DOUBLE. Evaluation needs two live borrowed values or scratch
owners at a time. Any retained borrow is scoped to the current immutable input,
parameter list or statement. No new ownership, I/O, publication, worker or
retry transition is introduced.

The eager comparison fold starts at FALSE for IN and ANY and TRUE for ALL.
An IN list is nonempty after binding, so a NULL search value contributes
UNKNOWN via each observed comparison. The first candidate can still fail
before it contributes its comparison result. Empty quantified arrays retain
the corresponding Boolean identity, including with a NULL tested value.

For `k` list elements and `n` reached predicate evaluations, worst-case
execution takes O(nk) scalar visits plus the operand expression and TEXT prefix
comparison work. Expression depth bounds the evaluator stack. TEXT retains the
existing charge for a possible common prefix. Parsing and binding take O(k)
list visits in addition to the child expression costs and retain O(k) child
links. The existing 8,192-node, 128-level and 10-million-unit statement bounds
cap list shape and evaluation. Eager source-ordered evaluation of arbitrary
expressions requires observing every reached element. Any specialization for
constant values must preserve checked work, error order and exact mixed numeric
identity before it can replace that path.

Verification covers exact match, duplicate and NULL members, NOT IN complement,
parameter and error order, aggregate context, precedence, typed comparisons,
row and consolidated inputs, statement rollback and the existing depth, node and
work bounds.
