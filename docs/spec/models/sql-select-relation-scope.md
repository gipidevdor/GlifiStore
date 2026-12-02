# Single-table SELECT relation scope

The pinned [SQL/Foundation BNF](../../../grammar/iso/sql-foundation-2023.bnf.xml)
defines correlation specifications, column references and qualified asterisks.
This refinement covers one base relation for GFS-SQL-001 and GFS-MODEL-001.
Its catalog and transaction authority is the ordinary pinned SELECT snapshot.

## States, modes and guarded transitions

The states are parse, resolve table, bind scope, bind reference, read and
reject. The parsed statement owns spellings, and the execution call borrows
its input schema and one effective relation name from the statement. In the
unaliased mode that name is the table's spelling. In the aliased mode it is
the correlation name, with optional AS. Existing unqualified column rules
apply in both modes.

| From | Guard | Action and outcome |
| --- | --- | --- |
| Parse | One FROM table with an optional correlation name | Own the original catalog table name and the alias separately. Existing clause starters still introduce clauses. Quoted and unquoted names use the existing exact spelling and folding rules. |
| Parse | A qualified column or a qualified projection asterisk occurs in SELECT | Own both parts. Limit qualified names to one qualifier and one column or asterisk. A projection asterisk expands in schema order and cannot use a projection alias. |
| Resolve table | The admitted catalog contains the original name | Borrow its schema and bind the effective name. Open and dependency tracking use the original catalog name. |
| Bind reference | The qualifier is absent or exactly equals the effective name | Resolve the bare column through the existing schema metadata. Apply the same grouping and type rules as a bare reference. A qualified ORDER BY key must name a direct source column projected at least once. If several projections name that same input column, any of those identical values can supply the key. |
| Bind reference | A qualifier is outside the effective scope, a column is unknown, or the qualified sort value has no direct projection | Return a checked binding diagnostic before any row or group evaluation. With an alias, the original table spelling no longer qualifies a reference in that scope. |
| Read | Binding and existing admission complete | Use the same typed columns, rows, optional scan batches and work budget as the corresponding unqualified form. Fast lookup and pruning use the same validated schema and ordinals. |
| Any active state | Existing parse, resource, type or row evaluation rejects | Return the ordinary checked first failure and drop private work. No mutation or new catalog generation is produced. |

## Limits and invariants

- The SELECT qualifier is resolved during externally observable binding, before
  any lookup, pruning, paging, grouping or output shortcut can skip rows.
  Binding runs against the admitted table on each call even with a cached AST.
- The alias changes only source-name scope. It cannot change the catalog
  table, read dependency, projection label, bare ORDER BY alias or ownership
  of table columns. A quoted name with a dot remains one identifier.
- Each parsed qualifier owns only its own admitted name bytes. SQL bytes,
  token count and AST node limits apply before the parsed owner is reused.
  The caller borrows each effective name only through synchronous completion.
- Name matching costs the inspected spelling bytes plus the existing
  schema-ordinal lookup. Grouping and projection use the existing bounds.
  For `c` schema columns and `p` projections, a query that requests qualified
  sort keys adds O(c + p) work and O(c) temporary ordinal storage to index
  projected source columns. That index is absent for ordinary sort keys.
  The `k` requested sort keys bind within the existing column limit and
  consume one schema lookup each. Qualification adds no per-row name matching,
  new I/O, retries or worker-owned state.

Refinement witnesses exercise aliases with and without AS, case folding,
quoted identifiers, qualified star, grouping, sorted projection and pinned
or consolidated input. Negative witnesses cover alias hiding, mistyped
qualifiers on empty windows, column absence, distinct projection and
pagination, and refusal to resolve output aliases as input-qualified names.
