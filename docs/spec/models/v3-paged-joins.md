# V3 relational execution with paged input and intermediate rows

Design review for GFS-SQL-001, GFS-TX-TABLE-001 and GFS-MODEL-001.
Compose the [relational JOIN binding and evaluation contract](relational-joins.md)
with the [V3 paged SELECT snapshot](v3-paged-select-execution.md) and its
checked file owner, the [lateral scope rules](sql-lateral.md) and
[expression subquery rules](sql-subqueries.md). A committed V3 query with
a relational FROM tree or expression subquery uses one checked snapshot.

| State | Guard and action | Outcome |
| --- | --- | --- |
| Bound arguments | Retain one issued epoch and serialize its file owner. Resolve the left and right schema through checked catalog pages. Expose both schemas to the ordinary JOIN and SELECT binder. | The ordinary plan owns resolved slots and result labels. Neither source has visited a row page. An admitted zero FETCH can finish here. |
| Sources | Read checked live locators in RowId order. Stage each exact typed row in its source owner. Self joins use the same staged source. A terminal fixed-width product count takes both checked live locator counts without acquiring row payloads. | Ready sources have an exact size. A source fault releases private state and produces no output. |
| Prefix | Borrow a resident row after staging finishes. The stage can retain up to 128 KiB of admitted native rows, counting row descriptors, value allocation capacities and TEXT capacity with its terminator. | Small stages can finish without acquiring a temporary file. |
| Promote | The next exact row exceeds the resident allowance. Open one private scratch descriptor and append every retained row in encounter order. Settle the new row after the prefix and release the resident payload. | The completed stage owns frame offsets by encounter ordinal. It does not return to resident mode. A partial write releases the private staged relation. |
| Join | Use the ordinary matcher, key order, NULL extension and guarded output admission on the two source owners. Append the complete admitted intermediate row or use the existing terminal cardinality witness. | The JOIN output has the ordinary encounter order, work, cell and payload extent. It is complete before evaluating a downstream filter, projection or result window. |
| Derived operand | Bind its SELECT in the ordinary local or lateral scope. Execute the prepared SELECT when its operand is demanded, with a paged result owner for the accepted rows. Apply DISTINCT, ordering, OFFSET and FETCH before the bag can supply the next operator. | The completed result owns the exact visible cells and encounter order. Retire the operand after the consuming stage. |
| Dependent operand | Admit the next supplying row to the statement work counter, then install its active correlation frame. Execute the right SELECT and finish its private result before testing ON or USING. | Consume matching candidates in order or admit the ordinary NULL extension. Release the right result and frame before advancing left. Small right results use the same fixed resident prefix as other private relations. |
| Describe expression subquery | Bind every reached syntax occurrence and retain its checked shape. Describe the source, binder and window even when a short-circuited expression will never demand the subquery. | A checked plan records scalar cardinality mode, existence mode or membership comparison domain. |
| Demand expression subquery | Execute the prepared occurrence once with the statement work and source owners. After SELECT completes, apply the scalar cardinality guard and ordinary total retained result row and payload checks. Prepare membership by excluding NULL ordinals and sorting through the ordinary comparison. | Repeated evaluations of the occurrence use the completed bag, its NULL witness and its sorted ordinal keys. Existence retains only presence. Rejected state is private to the statement. |
| SELECT | Replay the intermediate through the ordinary prepared evaluator. Route its value reads through the checked private owner. Run only on the owning thread while this scratch is borrowed. | Return owned final SQL rows, preserving the ordinary predicates, aggregate, ordering and window rules. |
| Rejection | On a rejected page or private frame, I/O error, size overflow, SQL error or exhausted allowance, release all unpublished owners. | No catalog, epoch, WAL or transaction contents change, and no prefix result is exposed. |

A spooled source borrows its complete cached row only during a call. Its cell
reads copy into caller-owned scratch so a second read may safely acquire
another ordinal. Classify that physical copy as an ordinary borrowed leaf
until an expression or result takes its logical ownership. Debit dependent
TEXT copies at the original ownership boundary, after reached comparisons
or result-byte checks. Eager row predicates pin one completed decoded row
per reached source and ordinal through their borrowed-field comparison.
Repeated references borrow the same pin. Retained computed TEXT still
uses the original predicate allowance. Resident sources lend cells until the last evaluated stage
retires their owner. A spooled row is checked against its declared width. Offsets and
row count are established before dependent reads. Scratch owners never
enter the catalog or supply a snapshot or durable byte. SQL work accounting
excludes physical scratch transfers and uses the ordinary matcher and output
admission, including first SQL failure. Scratch acquisition and I/O can
return an earlier physical error. Query memory for row payload is bounded by
the largest admitted rows and their encoding buffers, independent of input
cardinality, plus the fixed resident prefix allocation for each active owner.
Frame coordinates use the [checked private directory](v3-private-sql-rows.md#paged-indexed-coordinates),
with constant resident storage and linear scratch extent. Key metadata
can retain linear space in the admitted source or stage rows. Downstream
executors retain their ordinary bounded metadata and final results.

The joined table tree is staged in operand order. A parent needs at most
its two intermediate children. Any finished child of an active ancestor
may remain open through execution of its sibling, under the 64-source
bound. Each cursor inherits the paged SELECT page and visit allowance.
For a complete tree, named spool payloads are bounded by the snapshot's
catalog extent and one header per staged row. At most 63 intermediate
owners can coexist, each with a bound of 64 MiB plus 12 bytes per
admissible intermediate row, plus its separate bounded offset extent.
Closing a child intermediate releases its payload and coordinate owners.
Named input owners remain available for
later invocations at the same epoch and retire with the statement. A fixed
product count can use a staged source size or its earlier checked directory
count. If payload demand follows a directory count, reopen traversal with
its remaining page allowance.

The existing admitted source and nested SELECT limits bound live owners.
At most one private result per dependent invocation is visible to the
matcher. The statement-wide expression-subquery limits retain at most
100,000 rows and 64 MiB of typed values. Check the original bag's row count
and bytes before discarding membership NULLs, at the same boundary as the
ordinary route. Sorted membership stores an ordinal per non-NULL value and
borrows checked cells for each comparison. Sorting and binary search retain
the same logical comparison order and debit as the ordinary row sort.
Qualified comparison work uses the reviewed native library implementation.
For other native libraries, the typed ordinal carrier enters the same
algorithm as the ordinary owning row.

Expression subqueries never borrow active LATERAL captures. The immediately
enclosing derived SELECT may use captures according to its original prepared
plan. The snapshot owner and transaction read observations cover both
independently. The existing private transaction route supplies uncommitted
rows through its transaction-local authority.

An unmerged source with a unary signed primary key can witness the
ordinary monotone range strategy. While reading checked rows, compare live
keys strictly in encounter order and abandon the witness at the first
inversion. A consolidated prefix followed by delta rows does not supply
this witness. Bind the eligible equality and range once through the
original checks. Resolve boundaries through the checked row owner and
settle the existing direct range or key-prefix work before projection.

An unconsolidated named source may admit the ordinary unary primary-index
equality. Retain the checked live row identities in increasing runs as
the cursor stages rows. Reuse the normal fixed comparison admission,
including the argument domain, short TEXT condition and NULL outcome.
On a hit, read the checked typed index path in the same epoch, resolve
the returned identity through the live runs, and compare the admitted
source cell with the argument before using its encounter ordinal.
A miss checks the staged keys for an omitted live row. Computation
settles the ordinary prefix or miss work at the same point as the resident
lookup. A dense identity span requires constant metadata. With `G` gaps
the coordinate owner retains `O(G)` runs and resolves a hit in
`O(log(G + 1))`. The point costs also include the checked index path and
a staged record fault. Miss verification can read all staged keys.
Consolidated inputs keep their existing monotone witness and ordinary
predicate rules.

Let `L` and `R` be live source counts, `J` the admitted JOIN rows and
`B` the total bytes in staged inputs and JOIN outputs. Durable source I/O
reads the checked cursors once per distinct table. For each stage,
sequential scratch staging writes `O(B + L + R + J)` bytes and has at most
that extent live on disk. A scratch
fault reads one bounded frame. Repeated random access requires one such
fault per reached ordinal after the latest cached row. For an indexed join
the existing right sort and left search use `O(R log R + L log R + J)`
key comparisons and encounters. Residual and product shapes can require
`O(LR)` candidate visits with the existing explicit SQL work and
intermediate limits. Include key comparison width, scratch frame transfer
and downstream SELECT costs separately. No SIMD or parallel speedup is
claimed for file faults.

The `paged_join_parity` native engine test compares cold file and memory
results through aliases and merged labels, NULL and duplicate keys, all
preservation modes, empty and self-joined operands, compact signed-key
ordering, grouped and windowed output, and a pinned snapshot after another
commit. It grows consolidated and delta-backed sources past the private
resident prefix. Nested cases cover derived ordering and DISTINCT, LATERAL
captures and NULL extension, scalar cardinality errors, deferred expression
evaluation, membership NULL rules, checked directory count followed by
payload demand and the first reached failure before an outer result window.
