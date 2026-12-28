# Statement-local INSERT SELECT snapshot [I]

Refines GFS-SQL-001 and GFS-TX-001 under [ADR 0116](../../adr/0116-insert-select-snapshot.md).
Use [syntax](insert-select-syntax.md), [target evaluation](insert-select-evaluation.md)
and [verification](insert-select-verification.md). One call owns a private,
fully checked SELECT result. Parsing retains syntax only. A transaction
continues to have one authority and one entry view per statement.

| Guard | Transition | Outcome |
| --- | --- | --- |
| Query-only API, unhealthy owner or invalid syntax | Apply the existing public checks. | Existing rejection without staging. |
| INSERT with query source | Disable bounded point rebase and leave group preparation before evaluating the source. Observe all named, nested, joined and derived sources in normal SELECT order. | Read under the exact transaction snapshot and any earlier successful overlay, including a prior change to the destination. |
| Read error, bad markers, admission failure, memory pressure | End all borrowed reads. Preserve reached observations. | First SELECT error. No target access for insertion. |
| Entire query complete | Release file gate and lane. Retain the checked owning rows and column labels until staging returns. Reset the parameter span. Register the target under ordinary observation limits. | A writer publishing between phases cannot rebind the pinned owner. Never lock the writer around SELECT or borrow a durable cursor through installation. |
| Empty result | Bind the visible target, verify named columns and width even on zero rows. | Zero affected, ordinary observations retained, no new table edit or generation. No cell coercion is reached. |
| Positive result | Route through ordinary statement staging with borrowed result cells. Charge query limits first and the existing destination limits second. Use independent candidate or rollback guard. | No direct autocommit shortcut for an unevaluated query. Keep every accepted row in encounter order or discard the entire candidate. |
| Failure during staging | Release scratch and the answer. Preserve prior private changes. | Existing diagnostic. A caller can retry an explicit statement. |
| Commit or rollback | Validate all observed table revisions using ordinary transaction rules, including after a point-shaped result. Publish only through ordinary owner, WAL and acknowledgement. | Conflict on changed observed inputs to a writing transaction. Read-only completion retains ordinary rules. |

A prepared invocation always rebinds the source and destination. Each source row
is reached once per ordinary evaluation, including self-copy, where source
freezing prevents a growing scan. No caller buffer or row owner enters the AST,
generation, future callback or cache. Destination storage gets independent
cells. Parameters belong exclusively to SELECT. No transaction, file, epoch
or lane can be shared beyond the existing synchronous contracts.

Let Q be ordinary binding and execution, R reached answer rows, V owned cells,
B text bytes and D the existing checked destination path for the same values.
Time is Q + D plus dependency registration O(L log T) for L name bytes over
T observed tables. Additional live memory includes O(R + V + B) for the bounded
materialized result while the private mutation is staged. No generated SQL,
second parser or spool is needed for the transfer. Rejected fast paths can pay
both speculative and ordinary D, including full table, primary key and catalog
scans. Charge all ordinary scratch, page I/O, index, rollback and WAL costs to
their existing paths. A late destination rejection can pay Q plus all private
work. Source evaluation never repeats during a staging fallback. No new
persistent state, revalidation exception, automatic retry or durability mode.
