# Row predicate syntax

- Status: [P] parser refinement.
- Requirements: GFS-SQL-001, GFS-SQLSTANDARD-001, GFS-MODEL-001.
- Grammar authority: the pinned [SQL/Foundation BNF](../../../grammar/iso/sql-foundation-2023.bnf.xml) definitions for explicit row value constructor, row value predicand, comparison, NULL, DISTINCT, IN and OVERLAPS predicates.
- Implementation and oracle: `include/glifistore/sql/ast.hpp`, `src/parser/parser.cpp`, `grammar/sql.ebnf` and `tests/sql_tests.cpp`.

The parser owns its checked token stream and each resulting AST node. Start in
`Prefix` with the current token within the admitted stream. The transient
states are `FirstElement` and `AccumulatingRow`. A successful parent returns
`Scalar`, `Row` or `Predicate`. The two row modes are parenthesized and
explicit `ROW`. The caller retains the statement owner for binding and
execution. Row nodes describe predicands. The binder establishes where they are
allowed and checks matching degrees and scalar element types.

| From / guard | Transition and outcome |
| --- | --- |
| `Prefix`, open parenthesis or `ROW` followed by open parenthesis | Parse the first expression using the existing scalar and Boolean precedence. |
| `FirstElement`, parenthesized mode and closing delimiter | Return the existing expression and height. This path makes no row allocation. |
| `FirstElement`, separator comma | Admit one row node and retain the first element in source order. The explicit form also requires at least two elements in this subset. |
| `AccumulatingRow`, remaining element | Parse once, retain the owning child and check the new maximum height. A closing delimiter completes the row and a separator comma continues it. |
| `Row`, comparison, NULL test, DISTINCT test, BETWEEN or IN list | Keep the existing predicate precedence and node shape. Each row remains the owning child of that predicate. An IN list requires consistently scalar or row operands. |
| `Row`, comparison-precedence OVERLAPS | Require two row predicands of exactly two elements. Own each in source order using a dedicated predicate node. Prefix NOT and a following Boolean truth test use the ordinary predicate precedence. |
| Any state, malformed shape, missing delimiter or checked resource limit | Report the ordinary syntax or limit result at the first prohibited token. Drop the incomplete statement owner. |

OVERLAPS becomes a contextual token in the handwritten parser. The existing
quoted identifier route and column interpretation of bare OVERLAPS remain
available. Tuple creation and the predicate consume the same depth and node
limits as other expression owners. Parameter ordinals and component child
order reflect token encounter order. No row value is written to the catalog
or given an independent storage type.

For `E` visited expression nodes and `B` token bytes, the parser's row
refinement adds O(E) work within the existing O(B + E) traversal and O(E)
owned child links. The tuple vector grows amortized linearly and stays below
the statement node limit. Each child is parsed once. The existing recursion
bound applies before descending into components and the checked AST height
applies before accepting the completed predicate. Binding, evaluation and
their work caps are governed by the respective predicate models. The parser
has no worker, retry or I/O step.

Verify contextual and quoted identifiers, scalar parentheses, both row
spellings, AST ordering, positional parameter indices, precedence, incorrect
OVERLAPS degree, missing elements, nesting and generated grammar recognition.
The conditional parenthesis path admits a row only after seeing a comma, so a
wide kernel has no role in the individual token or allocation decisions.
