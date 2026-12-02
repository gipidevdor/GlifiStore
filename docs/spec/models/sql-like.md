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

## Inline preparation

After escape validation, patterns of at most 32 bytes use a local array for
decoded atoms. Each emitted atom consumes at least one source byte. Escape
pairs and folded percent runs can only reduce the atom count. The matcher
receives a span of initialized atoms for the duration of the call. Longer
patterns keep the growable vector. A literal island of at most 32 atoms uses
a separate local prefix-table array. Its zero entry is initialized first and
each transition reads only previously written entries. Longer literal islands
keep the allocated prefix table. Mixed-island storage is independent.

The preparation order remains escape validation, pattern decoding, subject
validation and island matching. Inline storage changes no logical work charges,
including the per-island prefix charges, and preserves the first checked failure.
The admitted short anchored and literal-island paths need no matcher heap
allocation. Added stack storage is fixed per active matcher. Worst-case time,
heap space, retained space and I/O remain bounded as above. The byte and atom
decisions are each O(1); neither scans nor allocates before admission.

## ASCII prefix validation

Subject validation admits an inspected prefix of at most the remaining work
budget, or the remaining input when there is no counter. A fixed-size word
load through `memcpy` tests the high bit of each byte without an alignment or
host byte-order dependency. A word with any set high bit is resolved byte by
byte until the first non-ASCII byte. The tail uses the same byte test.

Each accepted ASCII byte is an entire UTF-8 scalar with one reference work
unit. Charge that prefix in bulk and advance once. If input remains, use the
ordinary scalar decoder for the entire suffix. This avoids repeated word
probes in text with many multi-byte scalars. Each scalar either validates,
reports the first malformed input, or rejects before reading another byte
when the budget is exhausted. Escape and pattern validation still precede
subject validation, and all subject validation still precedes matching.
Embedded zero bytes are ordinary ASCII scalars. Word inspection and suffix
decoding have O(S) worst-case
time and O(1) auxiliary space, including dense non-ASCII input and short or
unaligned tails. It adds no retained state or I/O. Verify a high-bit byte at
each word position, invalid continuations, embedded zero, and valid and invalid
inputs at the work limit. Include short, long ASCII and Unicode controls in
paired native measurements.

Native refinement checks exercise UTF-8 scalar boundaries, exact case and
normalization behavior, NULL operands, escape errors, pattern precedence,
empty input, anchored and unanchored patterns, and nested expression use.
Repeated candidate prefixes and mixed islands test the work budget without
recursive traversal. Bound parameters and consolidated rows use the same
matcher.
Check lengths on either side of both inline limits, repeated literal prefixes,
folded percent runs and the long route against a separate dynamic-programming
oracle. Compare native Release observations with the prior source, including
short, empty, literal, mixed and long patterns.
