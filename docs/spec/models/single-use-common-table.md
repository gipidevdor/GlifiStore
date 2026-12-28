# Nonrecursive single-use common tables [I]

Refines the [prepared syntax model](explicit-sql-preparation.md),
[INSERT source](insert-select-syntax.md) and [lateral scopes](sql-lateral.md).
Admit one root WITH list. Each definition has exactly one direct use in
the FROM tree of a later definition or one root SELECT. Two roots may
share the list under the [binary UNION ALL](union-all-syntax.md) rules.
The same query envelope applies after an INSERT target list. Refine the
accepted operation to an ordinary non-LATERAL derived operand. Preserve
statement kind and one syntax owner.

| State and guard | Action | Result |
| --- | --- | --- |
| Statement root or INSERT source begins WITH | Reject explicit recursive syntax. Decode one ordinary name. Decline a duplicate name or a spelling previously reached as a physical source in an earlier definition. Read the optional nonempty column list, AS and an opening parenthesis. | Complete private header or the first name, list or delimiter failure. |
| Pending source | Charge one derived block against the existing depth and count limits. Parse the ordinary SELECT body on the same tokens, marker sequence and expression budget. Refuse a table reference to its own decoded name even if a physical table shares that name. | Complete private source and closing parenthesis, or first checked failure. |
| Definition complete | Accept a comma and a new definition or proceed to the ordinary root query. Only completed predecessors can supply derived operands of a later definition. | Exactly one direct named operand may consume each definition, including either operand of an ordinary join. Reject a nested use or duplicate reference, even across UNION ALL. |
| Matching named operand | Before supplying a default name check that any reference column list follows a written correlation name, with optional AS. A bare source followed by an opening parenthesis is a syntax error at that token. Convert to a derived node before simple-table compaction. Preserve the written alias or supply the decoded CTE name. Transfer the single list to the ordinary derived binder. Reject simultaneous declaration and explicit reference column lists. | One owned source with no table name lookup for the CTE, no lateral captures and no second evaluation introduced by expansion. |
| Consumers complete | Require every declared name to have exactly one user across all completed roots and definitions. Use normal trailing-token checks before publishing the arity. | An owning SELECT or INSERT, or the first parsing error with the previous arity intact. |

Each edge points to an earlier definition and no node has two consumers.
The last definition must be used at a root. By backward induction every
definition reaches exactly one root and no syntax tree is duplicated or
shared between execution contexts. Recursion, nested WITH, indirect use in
a nested block, unused definitions and multiple consumers remain outside
admission. Detect a nested definition at a parenthesized FROM boundary
after the ordinary parenthesis-depth check and before operand binding.
Recognize the unquoted WITH, optional RECURSIVE modifier, one identifier
token (including quoted and contextual join words), optional nonempty
column list and AS followed by an opening parenthesis. Reject this reached
header as unsupported at WITH. RECURSIVE itself can name a definition
before AS or its column list. Use the same modifier rule as at the root.
The guard borrows tokens without advancing, allocating, folding identifiers
or consulting markers. A missing header, malformed column sequence or list
exceeding the ordinary name limit declines to normal joined-table parsing
at the original cursor. A joined table named with can own an explicit or
implicit alias and column list. Preserve quoted names, a table aliased
with and the ordinary first error when a join is incomplete. A quoted name compares by its
decoded bytes after ordinary identifier folding. An alias hides the
source name. Relation arity, duplicate columns, captures by other
LATERAL operands, conflicting qualifiers, typing and first binding error
use their existing derived-table rules. The source body receives no
visibility into the consumer.

Resolve in lexical definition order. A table spelling that matches a
future definition is deliberately declined rather than silently switching
between a catalog source and a forward edge. Collect only named table
sources for this guard, including those in inner blocks of a definition.
An alias, column or qualifier is not a table spelling. Record ordinary
syntax markers in source order across all definitions and both consumers.
Admission allows direct joins in any operand order. The existing derived
binder visits definitions at their use sites, so first binding failure
follows the lowered tree. The right branch never binds the left branch's
tables or aliases through the statement-wide definition list.

For each pending definition track the height of its lowered query tree.
Initialize it to one for its own derived block. Include the maximum
lexical nesting depth reached while parsing its body. A consumed predecessor
of height H in a definition contributes 1 + H and at a root contributes H.
Reject before attaching an operand whose height exceeds the remaining
depth budget. Independent sibling definitions use the maximum height
and consume individual block credits from the same statement-wide pool.
The ordinary expression and join limits continue to apply per admitted
node and block, including each table factor that consumes a definition.

The shared block guard runs after a complete declaration header and
before publishing a pending owner or descending into its SELECT. At 16
consumed blocks, a trailing comma still demands an identifier. A duplicate
name, malformed list or missing opening delimiter keeps its ordinary
earlier diagnostic. An otherwise complete new header reaches the block
limit at the body token, with no seventeenth owner. Keep the existing
expression-subquery mode check before admitting a nested expression.
The transient checked header reuses its name and column storage on success.
Witness an admitted sixteen-block prefix with each competing suffix, and
both alias positions for a renamed or implicitly qualified source.

For any admitted statement compare with the explicit derived form using
the same marker identities, including bindings whose positions precede
outer projections in text. Ordinary parameters are numbered in lexical
order. Quoted and commented question marks are inert. A moved or reused
prepared program owns its syntax through the existing invocation lease.
The cache retains only the original bounded text and syntax. The
transaction observes the ordinary base names through the derived operand,
including its nested queries, and the INSERT target through ordinary
mutation staging. No CTE name enters the catalog, transaction observations,
files, or persistent schema. No additional read epoch or writer is needed.
The normal SELECT result, work, NULL, order and first failure contract
applies even for empty input and a zero FETCH.

For B statement bytes, T tokens, N source-name bytes, D definitions,
C alias bytes and F distinct base-name bytes in definitions,
use the ordinary lexer, join, SELECT and identifier limits. Consume each
source once with no token replay or cloning. Matching one pending name
against the bounded list costs O(D N) worst case in total, including
forward checks, with D at most 16. Keep definition names and aliases,
one owner per definition and temporary physical spellings. Additional
space is O(D + C + N + F) within O(B) syntax and O(T) transient token
space. At each unquoted WITH boundary the additional prefix check reads
O(1 + A) tokens for A candidate aliases up to the ordinary 10,000 names.
A declined attempt plus ordinary parsing examines that prefix at most
twice and uses O(1) extra space. The lookahead stops at the first header
boundary or the end sentinel, never descends into a body and charges no
source or expression twice. No unbounded hash or dependency graph is used. Nested count and
depth remain at most 16 and four respectively. Execution and I/O retain the exact derived
operand bounds including guarded fallback, row materialization, spills,
reads and transaction publication. A declined form produces no catalog
effect. Parser allocation failure releases private storage and returns
the ordinary checked limit. Verify scope, aliases, marker order, prepared
reuse, diagnostics, depth, generated grammar, native explanation and
source observation against the equivalent direct derived expression.
