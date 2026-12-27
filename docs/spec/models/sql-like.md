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
evaluated text. A direct scan may reuse its validated pattern within one
invocation as specified below. No matcher state persists across SQL calls.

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
unit. Charge that prefix in bulk and advance once. If input remains, validate
the suffix from that scalar boundary. Each scalar either validates, reports
the first malformed input, or rejects before reading another byte when the
budget is exhausted. Escape and pattern validation still precede subject
validation, and all subject validation still precedes matching.
Embedded zero bytes are ordinary ASCII scalars. Word inspection and suffix
decoding have O(S) worst-case
time and O(1) auxiliary space, including dense non-ASCII input and short or
unaligned tails. It adds no retained state or I/O. Verify a high-bit byte at
each word position, invalid continuations, embedded zero, and valid and invalid
inputs at the work limit. Include short, long ASCII and Unicode controls in
paired native measurements.

## Bounded UTF-8 word validation [I]

After the ASCII prefix, skip complete eight-byte words containing only
ASCII bytes and valid two-byte UTF-8 scalars. Read a word only within the
admitted prefix, with an unaligned-safe copy. Normalize its byte-lane order
for the positional checks. A lead byte must be in C2–DF. Its immediate next
lane must be a continuation byte. All continuation lanes must come from a
lead byte in that word. Reject a lead in the final lane from this refinement
because the next byte belongs to a subsequent word.

| State and guard | Action and outcome |
| --- | --- |
| Validated prefix, full admitted word | Classify byte lanes as ASCII, leads or continuations. Check the lead range and equality of the actual continuation mask to the lead mask advanced by one byte lane. |
| Word proved | Advance to the next scalar boundary. Charge one reference work unit per accepted byte. |
| Unproved word or partial tail | Keep the current scalar boundary and settle only the proved prefix. Resume the charged scalar decoder through the remainder. It reports the first malformed scalar or the earlier work rejection. |
| Whole subject validated | The anchored, literal and mixed matchers decode validated slices without repeating character validity checks. Charge each visited scalar's full byte width before comparing it or advancing its automaton state. |

The matching reader requires a nonempty slice starting at a scalar boundary
of the already validated subject. Prefix, suffix and island transitions
preserve that bound. After successful whole-subject validation, lack of work
is the only checked failure inside a repeated decode. Bulk charging a
validated scalar therefore preserves the first diagnostic. Pattern and escape
decoding continue to use the full checker.

Valid and rejected inputs use O(S) time and O(1) temporary space in subject
validation, including an unproved word followed by scalar fallback. Matching
keeps its existing time and auxiliary space bounds. The refinement retains
no per-subject state and performs no additional I/O or allocation. Verify
unaligned starts, a scalar crossing a word boundary, mixed byte widths,
malformed lead and continuation positions, tails and exact work exhaustion.
Native controls include repeated Latin characters, dense three-byte and
four-byte fallback, ASCII and mixed matches.

## Direct WHERE pattern reuse [I]

After ordinary binding, a SELECT admits a root WHERE LIKE or NOT LIKE with
a direct TEXT column, a non-null literal or bound TEXT pattern of at most
32 bytes, and an omitted ESCAPE or non-null literal or bound TEXT escape.
The scan owns the inline atom buffer and borrows the admitted pattern and
optional escape from the immutable syntax or current parameters until that
SELECT returns. Resolve the column ordinal on the bound table. Other
expression shapes, long patterns, NULL constants and nonconstant escapes keep
ordinary evaluation. No character validation or allocation occurs during
admission.

| State and guard | Transition and outcome |
| --- | --- |
| Row reached | Charge the predicate and all leaf visits before reading the bound column. A NULL subject returns no match without validating or charging the escape or pattern. The admitted leaves have no checked evaluation failure apart from the shared work limit. |
| Unprepared, non-NULL subject | Validate the escape and decode the pattern in source order using the ordinary charged decoders. Malformed input or an exhausted budget rejects at that row before subject validation. Retain the completed atom count and observed preparation charge only after successful preparation. |
| Prepared, non-NULL subject | Recharge the entire preparation. A valid escape and pattern charge one unit per byte, including quoted characters and folded percent runs. If work runs out, no other checked failure could have intervened during this already validated preparation. |
| Subject available | Validate and match with the ordinary subject and island rules. Evaluate the result in encounter order and preserve pagination and first rejection. |
| Scan complete or rejected | Discard the local buffer and borrowed view. Rebinding or reusing the parsed SQL starts with an unprepared matcher. |

This removes repeated constant decoding and column resolution in the
admitted scan. Preparation costs O(P) for P pattern bytes and a checked
escape of at most four bytes. Charge replay costs O(1) on subsequent non-NULL
rows. Retain at most 32 atoms and constant metadata per invocation. Subject
and island costs, logical work and I/O are as in the ordinary matcher. An
empty scan or one that reaches only NULL subjects performs no character
validation. Nonconstant escapes and private mutation paths retain the
ordinary matcher. Verify a multibyte escape, lazy malformed input rejection,
NULLs, distinct parameter values on rebinding and exact budget boundaries
against the ordinary evaluator.

## ASCII literal rejection runs [I]

Subject validation proves whether the complete input is ASCII. Only a
literal island with this proof and an ASCII initial literal may skip a run
of absent first literals when the prefix-function state is zero. Search an
admitted prefix of at most half the remaining work budget for the first
literal. Each skipped byte is one decoded scalar and one failed transition
from state zero. Charge two units per skipped byte and leave the first
possible match or non-admitted byte to the existing transition. If no byte
can be skipped, continue the scalar path.

The searched and skipped prefix stays within validated input and the available
work. Matching after a partial prefix or on a non-ASCII subject uses the
ordinary transition. Success, first matching end and the exact exhaustion
diagnostic are identical. Consecutive searches skip disjoint runs. The
worst case remains O(S + P) for the island, with O(1) extra space and no
new I/O. Review exact work boundaries, repeated prefixes, short tails,
non-ASCII fallback, scan NULLs and malformed patterns against the ordinary
matcher.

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
