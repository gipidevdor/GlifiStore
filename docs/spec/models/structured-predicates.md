# Structured SQL predicates

GFS-SQL-001 and GFS-SQLSTANDARD-001 refine the SQL/Foundation JSON predicate,
JSON exists predicate, row constructor and array constructor by enumeration.
Quantification over an enumerated array, including an empty array, is a
GlifiStore extension. The parser owns the tested expression and every operand.
The executor borrows text, parameters and table cells within the evaluation.
No structured value crosses the scalar result or persistence boundary.

| State and guard | Action and successor |
| --- | --- |
| Initial, positioned at a comparison | Parse `op ANY/SOME/ALL (ARRAY[...])` only for an ordinary comparison operator. Preserve source order and impose the statement's 8192-node and 128-level bounds. Non-quantified uses of these words remain identifiers. |
| Binding, quantified array | Require scalar elements or rows of a single common degree. Bind all elements, including when a decisive comparison is possible, using the existing scalar comparison domains independently per position. Reject mixed shape or domain before scanning. |
| Evaluation, quantified array | Evaluate the tested value once. Visit every array element in order. Compare rows using the ordinary equality or lexicographic NULL rules. ANY/SOME folds SQL OR starting at FALSE, ALL folds AND starting at TRUE. Later checked errors remain observable. |
| Binding, `IS [NOT] JSON [VALUE/OBJECT/ARRAY/SCALAR]` | Require TEXT or SQL NULL. The syntax assessor accepts duplicate keys. |
| Binding, `JSON_EXISTS(document, path)` | Require TEXT or SQL NULL document and a literal path. Admit the strict path subset with root `$`, ASCII identifier member names, quoted JSON member names and nonnegative decimal array subscripts. Decode path names and check syntax and overflow before scanning. |
| Evaluation, JSON | SQL NULL yields UNKNOWN. Admit the input byte count against the statement budget before scanning. Validate exactly one JSON value with JSON whitespace, exact number syntax, escapes, scalar UTF-8 and paired surrogate escapes. The 65th nested container yields a limit failure. Never convert numbers to floating point. |
| Scanning, active path | Walk the complete document including unselected descendants. On a selected object compare decoded member names case-sensitively. On a selected array count down to the requested zero-based element. Retire that array selection when its element is reached. A matching object member can have another matching occurrence later, so a failed descendant keeps the object's selection active. |
| Scanning, resolved path | A complete matching path to any JSON value, including JSON null, establishes tentative existence. Continue validating the whole document without comparing keys or selecting array elements. A missing member, wrong container or malformed document returns FALSE (default FALSE ON ERROR). A depth limit after a match remains a limit failure. |
| Scanning, type mode | Return TRUE for valid text satisfying the selected outer shape. Invalid syntax or malformed Unicode returns FALSE. Negate determined outcomes for IS NOT JSON. |
| Failure | Return the first binding, depth, resource or expression error using the statement's ordinary rejection and private mutation rollback path. No catalog publication, I/O, worker, retry or shared mutable parser state. |

For K array elements of degree D, binding and evaluation take O((K+1)D + B)
plus the cost of the source expressions, where B counts compared scalar bytes.
Streaming the array requires O(D) private fields plus their bounded retained TEXT.
The input order and SQL error contract require visiting all operands, including
those after a decisive result. Empty arrays still evaluate their tested operand.
For N text bytes and P path bytes, validate one monotone byte cursor in O(N+P)
time. Compare decoded keys only while their object carries a live path step,
and retire the comparison after the first mismatching scalar. Use O(depth)
bounded traversal stack and O(P) bound path storage. The reader decodes no
document tree, allocates no per-member state, and never recurses past 64
container levels. Limit paths to 64 steps and 4096 bytes before decoding.
Charge N execution units per document even on malformed text. Statement binding
visits each literal path in O(P) CPU time under the path and SQL byte caps.
Among J bound path expressions, locating the path by AST identity costs O(log(J+1))
comparisons during each evaluation. The statement owns O(sum P) decoded paths.

Review obligations cover empty/mixed/null arrays, composite equality and
ordering with NULLs, a late failed element, Unicode escapes and byte identity,
JSON null versus SQL NULL, duplicate object keys with a late path match, array
selection of one exact index, mixed and malformed suffixes, escaped keys, exact
nesting and path limits and rollback after partial progress. The parser, binder,
JSON reader and native scalar test exercise this admitted subset. General JSON
path filters, array-valued columns and recursively nested row types remain open.
