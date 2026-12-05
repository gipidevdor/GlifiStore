# Scalar character SIMILAR TO

This refinement covers the scalar `similar predicate` from the pinned
[SQL/Foundation grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml).
The authorities are GFS-SQL-001 and GFS-MODEL-001. The character domain is
valid UTF-8 with Unicode scalar equality and ordering.

The states are Parse, Bind, Evaluate, AdmitPattern, Ready, ValidateSubject,
Match, Return and Rejected. An owning SQL node retains the subject, pattern
and optional escape expressions in source order. The statement owns its
parameters, input snapshot and work counter. The matcher borrows text through
these owners for one synchronous invocation.

| State and guard | Transition and outcome |
| --- | --- |
| Parse, `subject [NOT] SIMILAR TO pattern [ESCAPE escape]` | Parse at comparison precedence with bounded contextual lookahead. Own the scalar operands in source order. |
| Bind, each operand is TEXT or untyped NULL | Return the nullable Boolean type. Any other type follows ordinary binding rejection. |
| Evaluate, ordered operands available | Evaluate each operand exactly once. A NULL operand yields NULL before inspecting any character bytes. |
| AdmitPattern, non-NULL input | Check the optional escape is one Unicode scalar. Bound the pattern to 1,024 bytes. |
| AdmitPattern, no escape and bounded classification proves LIKE equivalence | Reuse the scalar LIKE matcher and its work accounting. A constant pattern admitted for direct SELECT may use the existing lazy, statement-local LIKE preparation. |
| AdmitPattern, literals, wildcards, grouping, alternation, quantification or an explicit character enumeration | Compile one anchored position automaton, with at most 64 consuming positions, 64 explicit ranges and 32 nested groups. Admit `%`, `_`, `*`, `+`, `?`, alternation, ordinary characters, grouped patterns, and bracket enumerations with inclusion, complement or exclusion. Empty top-level input matches empty text. |
| AdmitPattern, braces or a named set | Report unsupported for brace quantifiers and named character sets. Malformed patterns, dangling escapes and limit failures yield their checked outcomes. |
| Ready, constant automaton admitted for direct SELECT | A direct TEXT column with a non-NULL literal or bound pattern and an omitted or constant non-NULL escape borrows those values through the statement. Validate the escape and compile on the first non-NULL subject. Keep the statement-local program and recharge its preparation, including escape decoding, for each later non-NULL row. |
| ValidateSubject, compiled pattern | Validate the entire UTF-8 subject using the shared word and scalar paths before matching. |
| Match, validated subject | Each set bit names an eligible consuming position for the next scalar. Visit set bits, combine the follow sets of matching positions, and accept if the final consumed scalar reaches a final position. The initial result follows the empty-word flag. |
| Match, ASCII scalar with several active positions and no active character enumeration | Charge one unit per active position using its population count. Intersect the active set with the admitted scalar's literal mask and the wildcard mask. Follow only the accepting positions and determine finality from the same accepting set. |
| Return | Complement a non-NULL result for NOT SIMILAR TO. No matcher state escapes the statement. A checked failure preserves the existing private-statement rejection contract. |

For concatenation, link the left fragment's last positions to the right
fragment's first positions. Propagate first and last masks through nullable
fragments. Alternation takes the union of both masks. Repetition links a
fragment's last positions back to its first positions. Only consuming
positions occupy bits, so nullable paths introduce neither epsilon revisits
nor a backtracking stack. Scalar range comparisons use inclusive endpoints;
explicit exclusions remove characters even when an inclusion covers them.
No collation, case folding, regex backreferences or locale state is retained.
The compiler decodes tokens in source order. A valid escape quotes a
metacharacter or itself.

The compiler indexes ASCII literals, wildcards and character enumerations as
it assigns positions. The range endpoints remain in the original sequence.
Each position's range offsets fit in eight bits because the compiler checks
the 64-range cap before adding an endpoint pair. An ASCII transition without
active character enumerations has one work unit for each active position and
no intervening character or range failure. Bulk charging after scalar
decoding therefore preserves success and work-limit rejection. The work
counter and transition state belong to the statement. A Unicode scalar, an
active enumeration or a single active position uses the ordered reference
loop.

For pattern bytes P, positions N, ranges R and subject scalars S, preparation
takes O(P + P N) work in the worst case, including nested follow-mask updates.
Validation takes linear time in subject bytes. Matching takes O(S (N + R))
work, including charges for position tests and range visits. The word mask
limits actual visits to active positions. Auxiliary capacity is bounded by the
admission caps and group stack. No subject copies, file I/O or participant
state are needed. Charges precede token decoding, followed position updates,
matching tests and range inspections. A cached direct preparation recharges
its accepted escape and compile work before subject validation. The original
three or four node visits are charged per input row, including NULL subjects.
Empty and all-NULL scans never prepare the constants and preparation failure
is never cached. Nonconstant escapes and non-root predicates continue through
the ordinary evaluator. Caching removes repeated preparation without changing
the sequential dependency between automaton positions.

The ASCII mask index occupies 128 words, one wildcard word and one
enumeration word. Initialization has constant cost and each appended
position adds at most one bit to the index. On an admitted ASCII step the
physical transition takes O(1 + A) work for A accepting positions. The
worst case has A = N. A declined step adds a constant guard and retains the
ordinary bounds. The index adds no allocation or I/O.

Verify UTF-8, range endpoints, escape handling, anchors, empty patterns,
alternation, repetition, negation, NULL and binding errors. Exercise the
position cap, malformed and unsupported forms, and first failure order on
private mutations. Compare equivalent LIKE and general automaton forms on
small and skewed inputs. The general transition depends on its predecessor
mask and the already bounded bit set; the native word UTF-8 validation path
is the available data-parallel portion. A wider hardware path requires
separate byte-order, short-tail and native performance evidence.
