# V3 paged table row source

- Status [I] checked row source for a retained append-only epoch.
- Requirement GFS-FINAL-PAGED-HTAP-001.
- Composition [checked row directory](v3-row-cursor.md), [typed row values](v3-row-values.md),
  [SQL catalog recovery](v3-sql-catalog-recovery.md) and [root epochs](v3-root-epochs.md).

The source binds one canonical table name under a retained immutable V3
root. A successful step owns one decoded live row in increasing RowId
order. Tombstones consume directory visits and emit no row. The schema
and snapshot identity remain the same for every step. NULL, native scalar
domains and overflow values use the common typed row reader.

| State and guard | Action | Result |
| --- | --- | --- |
| Bind an append-only epoch and a canonical name | Check catalog identity, name tree, descriptor, schema and the qualified references. Charge each page read. | Bound schema and row directory, or the first binding error. Binding visits catalog metadata. |
| Active, another live locator is available | Charge directory visits in encounter order and qualify the page, slot, RowId and version. Decode and own its exact values, then admit the row, cells and measured resident bytes before emitting it. | The next complete row. |
| Fresh bound source, a caller needs only an unfiltered count | Walk the same checked live locators, admit each row and its schema width against the row/cell limits, then apply the same directory end witnesses. | One exact live-directory count. The source reaches end. |
| Fresh bound source and the selected column has a nonempty unary BIGINT or TEXT index | Expose the primary column and the checked RowId high water for the caller's admission. An admitted point probe uses an argument of the exact key type and the existing checked comparator and index/directory/record witness under the same epoch and page budget. A native file cursor checks the file's health and settles the recorded metadata charge before borrowing its qualified binding. A callback cursor repeats metadata binding through its reader. | One owning hit, or an index miss that requires directory confirmation. |
| Index miss | Visit checked rows in directory order under the remaining page budget. Check the same typed key in each row. Reject the first reached failure or a row with an unindexed matching key. | Confirmed absence at directory end or terminal rejection. |
| Active, directory exhausted | Check available table witnesses, including the consolidated prefix and unary index presence. Release traversal scratch. | End. Later calls return end. |
| First failure | Return the selected binding, page, slot, format or capacity diagnostic and stop before visiting another row. | Terminal rejection. Later calls return closed. |

Any caller-provided page reader remains valid for the source's lifetime and
fills a complete scratch image or returns an error. File callers must keep
the file alive and serialize its I/O. Every referenced page stays within
the retained epoch and outside its reserved credits before the callback
runs. A page cache can grant a borrow only under the same retained identity,
reference birth and expected role. Records share the checked scratch row
page while their locators name it. The view and overflow scratch never
escape. The emitted row owns the values used by its caller.

The source verifies reached table structure and records. The counting mode
checks each reached locator's record reference, RowId and version against
the same bounds. It uses no value bytes, so record role, record slot,
payload and overflow errors remain deferred to operations reaching those
pages. Whole-catalog uniqueness, global capacity and untouched descendant
checks belong to the full admission/scrub path. An owning SQL result may
accumulate a prefix privately and must discard it when any later step
rejects. A caller that terminates early has checked exactly its visited
prefix.
An indexed hit checks the typed equality again in its reached record. A
miss requires a directory witness for an unscrubbed epoch and may traverse
every live row. Unvisited index and directory slots
remain deferred. The RowId high water includes
erased and skipped identities. A caller's execution proof can use it
only as an upper bound on the number of logical rows, within the caller's
work budget. A null index root retains the directory route.

A native file cursor retains the successful descriptor, schema and key
ordinal under its exact append-only epoch. The recorded metadata charge is
the number of checked page requests made during binding, including any
schema-backed name comparisons. Rewind preserves both the binding and the
remaining page allowance. A probe reserves the same metadata charge as the
ordinary path. Zero allowance rejects before consulting the file. With
nonzero allowance the file's current health is checked before a shortened
charge can reject. A successful charge reuses the already validated metadata
of the retained epoch and starts physical reads at the primary index. The
same checked point path resolves the reached index, directory, row payload
and stored key. A caller-provided page reader retains its full callback
sequence and first failure behavior.

For an all-`BIGINT NOT NULL` schema within the inline codec width, a
miss witness can decode the checked row into one reusable native span.
The existing codec verifies the complete inline prefix, length, byte
budget and tags in column order. Each admitted BIGINT payload has a valid
value for every bit pattern. Apply the same row, cell and resident byte
limits before comparing the key. If the codec declines an individual
record, the ordinary decoder on that same record determines its values or
first diagnostic before the cursor advances. This branch changes neither
directory order nor page charges. The reusable span is bounded by the
inline row width and publishes no value to the caller.

For directory height `H`, visited locators `L` and bytes `B` read and
decoded, the source works in bounded path space with time linear in the
visited page bytes, locator checks and emitted cell payload. The directory
cursor retains at most `H + 1` page frames. The table source retains one
record page, schema ownership and the space to decode one row plus its
overflow carrier. Counting takes time linear in the directory pages and
locators visited with no decoded row allocation and no I/O beyond binding
and directory pages. All binding, directory, record and overflow requests
share one decrementing page budget. Repeated pages are charged when
requested or when settling the native point binding. Consecutive locators
within one record page reuse its check. For `M` binding page requests, a
native point probe after binding avoids `M` physical metadata requests and
the repeated metadata decoding with constant auxiliary space. A probe
follows one checked index path, plus a checked directory path and one
decoded record on a hit. Miss
confirmation adds the worst-case cost of a full checked directory scan
while retaining only one decoded row.
The source provides no logical-rank seek. Sparse RowIds and tombstones
make the table's RowId high water unsuitable as a live row count.

Verify zero record reads at bind, exact decoded row order and values over
sparse identities and overflow, exact counts without row or overflow reads
even with tombstones or corrupt later record slots, bounded budgets before
callback, rejection at the first bad slot, and end and rejection behavior
on subsequent calls. Compare hit, miss and first reached witness failure
through the unary index, including a non-first key column and sparse RowIds.
Compare earlier and later epochs as immutable root views and verify that
the copying file reader's contracts remain unchanged. Compare native and
callback cursors at the exact page allowance and at cuts inside the metadata
and data requests, with a second lookup after rewinding the same binding.
