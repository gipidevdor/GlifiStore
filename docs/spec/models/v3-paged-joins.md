# V3 named JOIN execution with paged input and intermediate rows

Design review for GFS-SQL-001, GFS-TX-TABLE-001 and GFS-MODEL-001.
Compose the [relational JOIN binding and evaluation contract](relational-joins.md)
with the [V3 paged SELECT snapshot](v3-paged-select-execution.md) and its
checked file owner. This model covers independent JOIN trees over catalog
table references in a SELECT without expression subqueries.

| State | Guard and action | Outcome |
| --- | --- | --- |
| Bound arguments | Retain one issued epoch and serialize its file owner. Resolve the left and right schema through checked catalog pages. Expose both schemas to the ordinary JOIN and SELECT binder. | The ordinary plan owns resolved slots and result labels. Neither source has visited a row page. An admitted zero FETCH can finish here. |
| Sources | Read checked live locators in RowId order. Stage each exact typed row in its source owner. Self joins use the same staged source. A terminal fixed-width product count takes both checked live locator counts without acquiring row payloads. | Ready sources have an exact size. A source fault releases private state and produces no output. |
| Prefix | Borrow a resident row after staging finishes. The stage can retain up to 128 KiB of admitted native rows, counting row descriptors, value allocation capacities and TEXT capacity with its terminator. | Small stages can finish without acquiring a temporary file. |
| Promote | The next exact row exceeds the resident allowance. Open one private scratch descriptor and append every retained row in encounter order. Settle the new row after the prefix and release the resident payload. | The completed stage owns frame offsets by encounter ordinal. It does not return to resident mode. A partial write releases the private staged relation. |
| Join | Use the ordinary matcher, key order, NULL extension and guarded output admission on the two source owners. Append the complete admitted intermediate row or use the existing terminal cardinality witness. | The JOIN output has the ordinary encounter order, work, cell and payload extent. It is complete before evaluating a downstream filter, projection or result window. |
| SELECT | Replay the intermediate through the ordinary prepared evaluator. Route its value reads through the checked private owner. Run only on the owning thread while this scratch is borrowed. | Return owned final SQL rows, preserving the ordinary predicates, aggregate, ordering and window rules. |
| Rejection | On a rejected page or private frame, I/O error, size overflow, SQL error or exhausted allowance, release all unpublished owners. | No catalog, epoch, WAL or transaction contents change, and no prefix result is exposed. |

A spooled source borrows its complete cached row only during a call. Its cell
reads copy into caller-owned scratch so a second read may safely acquire
another ordinal. Resident sources lend cells until the last evaluated stage
retires their owner. A spooled row is checked against its declared width. Offsets and
row count are established before dependent reads. Scratch owners never
enter the catalog or supply a snapshot or durable byte. SQL work accounting
excludes physical scratch transfers and uses the ordinary matcher and output
admission, including first SQL failure. Scratch acquisition and I/O can
return an earlier physical error. Query memory for row payload is bounded by
the largest admitted rows and their encoding buffers, independent of input
cardinality, plus the fixed resident prefix allocation for each active owner.
Offset and key metadata retain linear space in the admitted
source or stage rows. Downstream executors retain their ordinary bounded
metadata and final results.

The joined table tree is staged in operand order. A parent needs at most
its two intermediate children. Any finished child of an active ancestor
may remain open through execution of its sibling, under the 64-source
bound. Each cursor inherits the paged SELECT page and visit allowance.
For a complete tree, named spool payloads are bounded by the snapshot's
catalog extent and one header per staged row. At most 63 intermediate
owners can coexist, each with a bound of 64 MiB plus 12 bytes per
admissible intermediate row. Closing a child intermediate releases its
descriptor and its frame offsets. Named input owners retire before the
outer evaluation resumes.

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
results through aliases and merged labels, nullable and duplicate keys,
all preservation modes, empty and self-joined operands, compact signed-key
ordering, grouped and windowed output, extent rejection before downstream
evaluation, zero FETCH after binding, and a transaction replaying its pinned
snapshot after another commit. It grows consolidated and delta-backed sources
past the private resident prefix.
