# Materialized INSERT SELECT [I]

Refines GFS-SQL-001 and GFS-TX-001 under the
[statement snapshot](insert-select-snapshot.md). Compose the ordinary
[SELECT and mutation evaluator](frontend-tooling.md) with
[private append](transaction-append.md) and [paged INSERT](v3-paged-insert.md).

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Parsed INSERT with a query | Run the complete autonomous SELECT once with its arguments, transaction snapshot and visible private edits. Finish ordinary binding, work, result and parameter checks before destination staging. | First source failure or an owned projection including labels for empty input. |
| Source ready | Keep the result alive only for this invocation. Resolve destination columns in INSERT order, reject duplicates, check row and cell capacity, then match the projection degree even for zero rows. | First reached destination failure or an admitted positional mapping. |
| Row available | In SELECT encounter order charge one leaf per projected value against the ordinary INSERT budget. Borrow checked cells synchronously. Apply the same TEXT staging limit, omitted NULLs, target-order coercions and append callback as VALUES. | First reached failure or one complete private row. No SQL rendering, reparsing or new parameter markers. |
| End of source | Use ordinary uniqueness, extent, private staging and transaction publication. An empty projection result still requires a valid target and degree. | Exact affected count and no returned data rows. A failed stage exposes no prefix. |

The source is complete before any destination change, including self-insertion.
Keep the SELECT work counter separate from the 10,000,000-unit target
counter. The latter charges one visit per supplied cell, in source order,
as for a parameter leaf. The ordinary SELECT cap of 100,000 rows applies
before the destination's row, cell and identity checks.
Only immutable syntax can be shared across invocations. The ordinary SELECT
observations and transaction conflict checks still apply. The append phase
uses no source parameters. The positional parameter shortcut requires actual
VALUES expressions. A declined append can retry ordinary staging from the same
owned values without rereading the query or moving from the source.

For R projected rows, D supplied columns, W destination columns and B value
bytes, add the ordinary SELECT cost and retained result limits to the usual
INSERT cost. Each target evaluation performs the existing name resolution,
then O(R(D + W) + B) work for mapping and copying before key checks, codecs and
publication. Keep O(W) auxiliary ordinals and row slots plus the current row's
owned bytes, the bounded SELECT result and ordinary private staging. A failed
fast route followed by general staging can repeat the entire target pass.
For empty input with named targets, build the existing schema lookup once
from the borrowed W columns, retaining their names and O(W) entries for
O(W log W) name comparisons in the indexed case. Ordinary lookup and
duplicate checks still apply. Empty input without names compares widths
in constant time once the target schema is available.
No new catalog traversal or durable format is required by the mapping.

Check empty input, mismatched degree, reordered and omitted targets, typed
parameters, self-reference, late duplicate or constraint failure, rollback,
private visibility, competing publication and reopen on both storage owners.
Native verification is pending.
