# Shared delta-row ownership

- Status: implemented
- Requirements: GFS-TX-001, GFS-CONC-PUB-001, GFS-HTAP-001, GFS-PERF-RSS-001
- Decisions: [ADR 0018](../../adr/0018-shared-delta-row-blocks.md), [ADR 0033](../../adr/0033-memory-primary-key-update.md)
- Composition: [engine and concurrency](engine-concurrency.md), [private row mutations](borrowed-select-input.md), [transaction append](transaction-append.md), [V3 SQL publication](v3-public-sql-publication.md)

Each table's delta owns a [shared directory](delta-row-directory.md) of
sections with eight groups each. A group has 32 block slots. The directory
records the logical row count and common positive row width. An empty delta
can omit the directory. Each block owns one array of contiguous cells in row order. The generic
representation uses `Value`. Narrow rows use 64 slots. Wider rows use the largest power of
two up to 64 that fits 512 cells, with one slot for rows wider than 512 cells.
Active rows occupy a dense prefix. The block shift and slot mask locate a row
in constant time, and the slot and width bound its span within the block.
The block ordinal determines the section, group and block slot.
Unused cells are initialized and inaccessible through logical rows.
At most one block is partial. Block layout is private to memory. Catalog
encoding consumes the existing row sequence, type tags and logical extent.

The initial state is empty, with either no directory or a reserved directory
of known width. In memory, file and parallel modes the same layout and ownership
rules apply. A table's admitted schema fixes its width until the delta is
replaced. An append with zero-width or inconsistent rows is a private caller
contract error, checked before existing rows or detached input are touched.
Indexing outside the logical row count is a caller precondition violation.

Published catalog owners expose immutable tables. A private candidate can
acquire a shared directory by copying its table. Only its serialized owner
can request mutation. Extension and indexed edits detach shared state before
changing it. A table copy permanently freezes the shared directory with an
atomic marker and shares its row values. An indexed edit copies at most the
directory of section references, one section of group references, one group
of block references and the single block containing the row. Later edits can
reuse private nodes.
Untouched blocks retain their owners, even
when their rows hold TEXT or other owning values.
Admitted boxed UPDATE replacements can skip the superseded cells when
preparing a detached block. The [owning replacement refinement](memory-point-update-transactions.md#copy-on-write-for-owning-replacements)
defines the omitted-cell lifetime and allocation guarantees.

| Transition | Guard, effect and outcome |
| --- | --- |
| published → private candidate | Copy the table, freeze and share its directory. Retain the published owner according to the transaction snapshot contract. |
| owner → borrowed read | Borrow the live owner's logical range or one row in bounds. Resolve ordinals in constant time. Release row and range borrows before mutating that owner. |
| private candidate → detached row | For an in-bounds edit, prepare any needed private directory, section, group and block. Publish the detached storage within the candidate only after allocation and copying succeed. Return a mutable cell span for the synchronous edit. |
| private candidate → extended delta | Admit the resulting row count and prepare any required private directory, inherited tail section and group, partial tail block copy, and additional sections, groups and blocks. Once preparation succeeds, move the detached cells into their slots, then increase the logical count. Append consumes row values on success. Logical rows and detached input remain intact if preparation fails. |
| private candidate, append fits the occupied tail block | Check the physical count and use the existing writable-row detachment on the last physical row. The same block contains the entire successor slice. Retain the gap translation and every untouched block. Copy admitted values and advance the logical count only after detachment succeeds. |
| decode-local delta → filling row | The decoder has admitted the width, extent and row count. Prepare and attach a block if needed, expose the next initialized slot, then fill it in schema order. Cells stay at fixed addresses through subsequent decoder appends. |
| filling row → decode-local delta or rejected catalog | Validate each cell and check its key at the original position in decode order. On any failure discard the private catalog. Accept the completed catalog only after all cells, keys and input bounds have passed. |
| private candidate → replaced delta | Construct the replacement from detached rows, then move its ownership into place. A clear releases the candidate's directory. Earlier owners keep their rows. |
| private candidate → published | Existing statement and commit checks publish one immutable table owner. Clear transient mutation borrows before handing off that owner. |

A serialized private owner cannot be copied, moved or edited again while it
holds a mutable row span. While filling a row, the decoder may synchronously
read the admitted prefix to replay primary keys. The prefix excludes the row
being filled. Different owners can share the immutable directory and its
descendants concurrently. A fresh directory is editable. Detaching a frozen
directory marks its inherited sections read-only. Detaching an inherited
section or group marks its inherited children read-only. An edit of an
inherited block requires a block copy. A private block permits row mutation
when its entire path is private.
Frozen directories and inherited nodes never become editable when other owners
release them. Reference counts only retain lifetimes.
The monotone atomic marker does not synchronize row reads and writes across
owners. Snapshot publication and the enclosing owner-transfer contract supply
that ordering. Every live access requires a retained catalog or container
owner, or a borrow from one. Parallel readers traverse stable owners.

The executor may hold a pointer to the live delta object across serialized
edits and resolve a fresh ordinal on each access. Row references and views
into the editable owner end before the edit. Consolidation workers borrow
immutable delta rows and construct independent output columns before the
candidate releases its delta.

The enclosing engine admits row, cell and encoded size bounds before publishing
any mutation. Block allocation preserves the logical append on
allocation failure. The engine prepares the written-table entry before
appending. It removes an entry newly installed for this statement if append
throws. Successful append changes the encoded extent and clears stale point
metadata after the no-throw row moves. A reservation changes only unobservable
private directory capacity and does not create sections, groups or row blocks. A block has up to
512 cells or one wide row, so reserving a directory for a wide schema does
not preallocate a block of 64 wide rows. An ordinary append prepares all
required blocks and any detached tail before moving input cells. Cell moves
and the final row count update do not allocate. The decoder owns its table
exclusively. Key validation may borrow from its fixed-address cells until
that table finishes decoding. A failing decode unwinds those borrows before
destroying the table. Allocations can fail under the enclosing resource
contract. No operation waits for a block owner to release a reference. Capacity grows
geometrically where needed. Groups and blocks have no disk addresses or
serialized fields. Fault
ordering, catalog generation, statement diagnostics and the single commit
authority retain the enclosing contracts.

Verify dense logical ordering across section, group, narrow and wide block edges, ownership
sharing of untouched rows, selective row detachment, append to a shared partial tail,
permanent freezing after a copy drops ownership, and lifetime after a candidate
drops or replaces its directory. Use production entry points for pinned readers,
read-your-writes, failed statements, staged appends, consolidated base and delta,
and exact typed values after reopen.
Run the concurrent checks with native TSan and separately run ASan/UBSan.
Compare point staging and bulk insert with the matching native baseline.

## Native BIGINT cells

An admitted schema with a positive width and only `BIGINT NOT NULL` columns
selects integer blocks when SQL creates the table or when V3 recovery
admits its schema. An admitted primary key shares this layout. Other schemas
select `Value` blocks.
A delta retains its selected cell type across copying, clearing, and
replacement by SQL. The selected cell type covers only the delta. An
existing consolidated column segment keeps its own storage. File, memory,
pinned readers and parallel execution use the same schema admission.
Internal callers can construct a generic delta for an eligible schema.
SQL-created and V3-recovered tables select the native representation from
schema admission. Replacements retain the selected cell type even when
all rows are deleted.

| State and event | Guard, transition and outcome |
| --- | --- |
| admitted schema → empty delta | Select the cell type. No block is allocated. |
| empty or filled delta → extended delta | INSERT has coerced and validated every detached row. Prepare the ownership path and all required blocks before moving `Value` cells or copying signed integers. Advance the row count after population. A preparation rejection leaves row contents and staged input intact. |
| decode-local delta → filling integer row | Validate the count, extent and schema. Obtain a privately owned initialized slot. Read and check each wire cell in its original order before installing its signed value. Failure discards the private catalog. |
| immutable or private delta → borrowed read | An in-bounds scalar load borrows a generic cell or fills caller-owned `Value` scratch for an integer. The caller retains independent scratch for simultaneously live operands. A row is copied into owning storage at a result, materialization or encoding boundary that requests `Value` cells. |
| immutable or private delta → typed key borrow | Resolve the live ordinal under the retained directory. With a checked BIGINT shape, borrow the signed object directly, including a signed object inside a generic cell. Membership checks may retain these borrows while the source stays immutable. No boxed key is retained for an ordinary native index. |
| private candidate → row updated | Complete binding, predicate evaluation, and all right-hand sides before obtaining writable storage. Prepare copies of any inherited ownership nodes. Install the already-admitted replacements and preserve simultaneous assignment semantics. |
| private candidate → native point DELETE | Prepare the bounded gap map and any detached directory. Signed cells own no separate resources. Install the successor logical sequence without copying or clearing the masked block. Borrowed native slices end at the next gap or the block boundary. |
| private candidate → delta replaced or cleared | DELETE and UPDATE rebuilding from a column base construct replacement rows in the selected cell type. Consolidation clears row owners after completing the output segment. A retained catalog keeps its older blocks. |

A block owns one array, either `Value` or `std::int64_t`. Both use the same
logical row addresses and copy-on-write geometry. A typed block retains one
64-bit cell for each admitted slot. Unoccupied slots contain the representation's
initial value, which is outside the logical row extent. Generic spans and
integer spans have disjoint caller preconditions. Expressions preserve the
scope of scratch lifetimes and borrow existing generic cells including TEXT.
A scratch result lives until its caller overwrites or destroys that slot.
Ordered and grouped comparisons use independent slots for each operand.
Parallel callbacks own their scratch. Persistent results and keys own their
values or retain the existing generic borrow under its original lifetime
contract.

The enclosing statement validates NULL admission, parameter count and SQL
errors. Internal typed writes receive checked signed cells and valid ordinals.
Any staged type or width mismatch guarded by the container is rejected before
copying the ownership path. Allocation exceptions use the enclosing operation's
resource contract. Block copying follows the existing non-waiting owner
separation and immutable publication rules.

The V3 writer emits the BIGINT tag and explicit little-endian 64-bit
payload for each integer. Checked recovery installs typed values in row order. Signed primary-key membership borrows stable
integers and ordinary key domains keep their stable generic cells. For width
`C` and `R` occupied native slots the block payload is `8 R C` bytes.
An unfragmented block view uses constant work. A fragmented one uses at most
one binary search of the bounded gaps and never exposes removed values.
Paged record construction can expand one integer row into reusable scratch.
No native row shape or gap coordinate is persisted.

Refinement requires exact signed extrema, value and NULL diagnostics, stable
readers across writes, and bounded append and detach at block and group edges.
Verify projections, ordered and grouped operands, simultaneous UPDATE,
DELETE, consolidation followed by mutation, byte-exact catalog round trips,
and rejection of malformed wire cells. Compare isolated native Release
process peaks for insertion, aggregation and reopen. Sanitizer and concurrency
checks exercise the shared owner and temporary operand lifetimes.

### Direct SUM over integer cells

A bound `SUM(column)` over a nonempty group can read native integers directly
when the input has an integer delta, no base rows and admits another expression
level. The group yields each ordinal in the existing order, including filtered
or grouped members. Resolve the bound column once. Charge two existing work
units per member before reading and adding that member. Start from zero, which
admits the first signed operand exactly, and check signed addition on each
member. Any budget or arithmetic rejection terminates the statement at the
same logical member. Zero-member groups, other expressions, mixed input and
the depth boundary keep general evaluation. A direct scan retains the source
owner and consumes only bounded scalar scratch. It runs on the evaluating thread.

Refinement includes exact empty-group NULL, signed extrema, prefix overflow
with later compensating values, grouped ordinal order and the execution-step
limit. Compare aggregate timings with the same nine-pair instrument and keep
measurements from the source that passes the complete set of checks.

#### Vectorizable reduction of a dense group

A dense group starts at ordinal zero and visits consecutive rows. For a
one- or two-column native delta, the evaluator borrows a contiguous window
within the current block. It limits work to the remaining group rows. A
projection stride fixed at one or two exposes the read-only loop as two
independent unsigned reductions. The loop computes the modular sum of the
selected cell bits and the bitwise OR of their unsigned magnitudes. Magnitude
is computed with unsigned subtraction for negative cells, including the
magnitude of `INT64_MIN`.

Let `r` be the positive window length and `m` the OR mask. Every prefix sum
of the window has magnitude at most `r * m`. Check the multiplication bound
before forming it. The fast transition requires that the incoming sum plus
or minus this bound fits in `int64_t` and that all `2 * r` work units are
available. Charge the units and advance the accumulator by the modular sum
interpreted as a signed integer. Under these guards this is the exact sum of
the window and every intermediate ordered addition succeeds. If the bound
or work check fails, visit the window one row at a time with the original
charging and checked addition. The failed admission has no semantic side
effect. The source and unsigned reductions have no shared mutation or scratch
allocation.

Sparse groups and other widths use the original direct scalar traversal.
This refinement uses portable source arithmetic and relies on the native
compiler for SIMD selection. Its acceptance requires a matched scalar control,
observed native vector code, and adversarial checks where a wide magnitude or
an insufficient remaining budget triggers the exact fallback.
