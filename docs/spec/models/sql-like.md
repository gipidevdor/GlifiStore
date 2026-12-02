# Scalar character LIKE

The bounded character predicate follows the `character like predicate` shape
in the pinned [SQL/Foundation BNF](../../../grammar/iso/sql-foundation-2023.bnf.xml).
The authorities are GFS-SQL-001 and GFS-MODEL-001. The character representation
for this predicate is valid UTF-8. Literal matching is case sensitive and uses
Unicode scalar equality without locale, normalization or case folding.

## Contract [I]

The states are parse, bind, evaluate, validate, prepare islands, match, return
and reject. Parsing owns two scalar expressions and the optional escape
expression in source order. The caller owns its SQL expression, bound
parameters, immutable snapshot or statement-private input, work counter, and
any local automaton state. The matcher holds only synchronous views of the
evaluated text. No state persists across rows or SQL calls.

| From | Guard | Action and outcome |
| --- | --- | --- |
| Parse | `subject [NOT] LIKE pattern [ESCAPE escape]` at comparison precedence | Own a predicate node and two or three children. Pattern and escape bind tighter than logical conjunction. The existing expression limits and contextual identifiers apply. |
| Bind | Subject, pattern and optional escape are scalar TEXT or untyped NULL | Bind each child once in source order and yield a nullable Boolean. Reject the first incompatible operand through existing expression binding. |
| Evaluate | The predicate is reached | Evaluate each operand exactly once in source order. For any NULL result, return NULL and perform no character validation or matching. |
| Validate escape | The optional operand is present | Require one valid Unicode scalar. A missing escape clause gives all nonmetacharacters literal meaning. |
| Validate pattern | The optional escape is valid | Decode all characters and combine consecutive unescaped percent signs. An escape must precede percent, underscore or itself. Return checked invalid argument for malformed UTF-8, dangling escape or invalid escaped character. |
| Validate subject | The pattern is valid | Validate the entire subject as UTF-8 before testing a match. Return checked invalid argument on malformed input. Character checks here do not change which byte strings are admitted by TEXT storage or other operations. |
| Match | Subject and pattern are validated | Percent admits any sequence of characters, including the empty sequence, and underscore admits exactly one Unicode scalar. Match literal and single-character portions between percent signs in order. The first and last portions are anchored as indicated by the pattern. |
| Return | Matching is complete | Return the Boolean match, complemented for NOT LIKE. A type, syntax, value or work failure discards local state. Existing statement-private rejection preserves prior published values. |

The matching invariant fixes each matched middle island at its earliest
ending position. Any alternative match ends there or later and gives the
remaining islands no more input. Prefix and suffix checks bound the shared
middle interval. No mismatching candidate or escape creates alternate
recursive branches. Empty and escaped pattern elements follow their ordinary
literal or quantified roles. Exact work is charged to the existing shared
statement counter before character decoding, membership-mask comparisons and
automaton visits. The checked result has no reference to evaluated text.

## Bounds and refinement obligations

Let `S` and `P` be subject and pattern bytes. UTF-8 validation and pattern
token preparation take O(S + P) time. Anchored portions and literal-only
unanchored islands take linear time in their combined pattern and scanned
input, using the literal prefix function for unanchored search. A mixed
island of `p` scalar atoms uses a bit-parallel prefix transition with
`w = ceil(p / 64)` words. Its sparse literal masks take O(p) slots and
O(p log(p + 1)) preparation comparisons. Scanning `s` characters takes
O(s (w + log(p + 1))) time in the worst case, including lookup and state
updates. An all-underscore island consumes exactly its admitted width.
Scanned intervals of successive islands are disjoint. Only one island's
prefix table or automaton is retained at a time. Auxiliary storage is O(P)
and no subject copy, backtracking stack, regex engine or new I/O is needed.
Existing one MiB TEXT values and the statement work counter bound admitted
scratch and visits, including on rejected and repetitive inputs.

Native refinement checks exercise UTF-8 scalar boundaries, exact case and
normalization behavior, NULL operands, escape errors, pattern precedence,
empty input, anchored and unanchored patterns, and nested expression use.
Repeated candidate prefixes and mixed islands test the work budget without
recursive traversal. Bound parameters and consolidated rows use the same
matcher.
