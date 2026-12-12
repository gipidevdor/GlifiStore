# Full-text term membership

The GlifiStore expression `FULLTEXT_MATCH(document, query)` searches for every
distinct query term in a TEXT document. Terms may occur in any order. This SQL
extension has one mode, an unindexed scan with ASCII case folding. For example,
`FULLTEXT_MATCH('Caffè e pane', 'PANE caffè')` returns true. The query contains
literal terms. Percent signs, quotes and other punctuation separate terms.

## Contract and design review

GFS-SQL-001 and GFS-MODEL-001 apply. The starting state owns admitted SQL
tokens. The parser constructs one expression with two scalar children in source
order. Existing SQL byte, token, node and depth limits govern construction.
The function name remains available as a column identifier.

| State and guard | Transition and outcome |
| --- | --- |
| Parsed | Bind document, then query, to TEXT or untyped NULL in the statement's existing scope. Reject a missing parameter or incompatible type before scanning rows. |
| Bound and reached | Evaluate both operands once from left to right with the ordinary expression checks. If either is NULL, return UNKNOWN. |
| Non-NULL inputs | Admit a query of at most 1,024 bytes. Decode its UTF-8 scalars in order. Admit at most 32 distinct folded terms. Reject malformed UTF-8 and exhausted statement work at the point encountered. |
| Query prepared | Scan the document in UTF-8 scalar order. Tokens are maximal contiguous runs of Unicode letters, marks or numbers according to the native Core Foundation alphanumeric set. ASCII classification uses the equivalent literal ranges. Fold ASCII A through Z to lowercase for comparisons. Other scalars compare by exact encoding. |
| Scanning | Mark each matching term once. Continue decoding through the end, including after all terms match and on an empty query. A malformed trailing scalar or exhausted budget rejects the expression. |
| Document exhausted | Return true for a nonempty dictionary with all terms marked. Return false otherwise. A repeated query term has the same membership condition as one occurrence. |
| Rejection | Discard private statement output and candidate mutations through the existing execution boundary. Earlier successful statements retain their normal transaction visibility. |

Token slices borrow the two evaluated operands synchronously. Each computed
operand has its own owner until the search returns. Parsing and binding retain
no search text. The dictionary, marks and counters belong to the current
invocation. No table index, file I/O, retries or worker synchronization enter
this transition. The host Unicode repertoire determines membership of newly
assigned characters. Matching preserves accents and scalar sequences. The
profile provides neither stemming nor Unicode normalization.

For query bytes Q, document bytes D and T distinct terms, decoding needs
O(Q + D) time in the worst case, including an empty dictionary and invalid
final bytes. Sorted dictionary lookup takes O(log(T + 1)) comparisons per
token and examines at most the token's own bytes per comparison. Inserting a
new term can shift O(T) borrowed slices, at most O(T²) shifts for all distinct
terms. Total worst-case time is O((Q + D) log(T + 2) + T²) with O(T) auxiliary
descriptors, capped at 32, constant output space and zero retained search
storage between calls. Across rows, sum these per-call costs, including
query preparation each time. Reading all D bytes is necessary to distinguish
a malformed final byte. Empty inputs, a single long token and 32 common-prefix
terms obey the same bound. Each decoder byte consumes a statement work unit.
Comparisons consume one unit plus one per 64 complete bytes of the shorter
token, charged before traversal. Each shifted descriptor consumes one unit.

Refinement checks cover independent term order, repeated terms, punctuation,
word boundaries, NULL propagation, both caps, UTF-8 error order, filters on
delta and consolidated rows, and rollback of a partially evaluated mutation.
The grammar and implementation are in `grammar/sql.ebnf`,
`src/parser/parser.cpp`, `src/execution/executor.cpp` and
`src/platform/fulltext_word.cpp`. Focused oracles run in `tests/engine_tests.cpp`.
