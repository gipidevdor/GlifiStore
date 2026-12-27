# Composition across GlifiStore

- Status [I]. Local executable checks cover the refinements identified below.
- Requirements GFS-ARCH-001, GFS-MODEL-001 and GFS-OPT-001.
- Authority [operational model](../operational-model-v1.md) and the component models in the table.

## Domains and effects

An operation has a domain of admitted values, a concrete owner and a mode.
Its outcome contains a value or diagnostic, the work settled up to that
boundary, and the successor owner state. If success passes its checked output
to the next operation, this composition associates in source order. A
failure stops that composition at the same boundary. This rule does not
authorize retrying after an effect, catching a different error, forgetting
work already charged, or extending a borrowed lifetime.

The identity of a value algebra, such as an empty sequence, is distinct from
an effect-free operation. An empty result can still require binding, validation
or output checks. A whole-pipeline replacement needs both the value law and
the corresponding observation law. A parallel or vector strategy may change
the physical schedule only after validating their common domain and proving
which intermediate events may be hidden. A proof retains its owning schema,
catalog generation, input span or file extent according to its authority.

## Composition at checked boundaries

Let `α` project a concrete state to its admitted logical value and `obs` give
the observations at a component boundary. For a strategy `S` implementing
operation `F`, require `α(S(x)) = F(α(x))` on success and equal `obs` through
the first observable failure. If the operation returns a borrow, the equation
also relates each result to the owner that keeps it live. On a private
candidate, relate the installed successor and every retained predecessor
separately. A retry or fallback begins at the precise state allowed by the
failed guard, with earlier observations intact.

The form of composition depends on what the operation exposes.

| Kind | Law and proof obligation |
| --- | --- |
| Pure value transformation | Identities and reassociation apply on the admitted domain. Check exact value equality and representation when either is observable. |
| Ordered fold or stream | A concatenation is the left prefix followed by the right suffix. A summary can replace a prefix only if it preserves what the suffix needs, including checked work, offsets and suspended owners. |
| Independent private ranges | Join disjoint completed results using their logical position. Check exact coverage and acknowledge every accepted worker before releasing the underlying borrow. |
| Private edit or durable effect | Admit and prepare each step before its publication authority acts. Equivalent payloads can have different revisions, failure boundaries or acknowledgements. |

At a strategy boundary, use three checks where applicable. Compare the whole
logical result, compare the visited prefix or first failure, and compare the
owners visible after rejection, on success and to pinned readers. Finite laws
can verify the pure operation independently. Cross-layer tests exercise the
concrete guarded route with an ordinary implementation or an explicit oracle.

For example, the same [deletion-boundary law](memory-primary-key-lookup.md#bounded-deletion-coordinates)
translates ranks in two different coordinate spaces. The
[WAL frame traversal](storage-foundation.md#ordered-wal-frame-inspection)
shares the ordered read schedule while leaving each format's inspectors in
charge of validation. The [grammar compiler](frontend-tooling.md#tl-gram-prototype-grammar-compiler-and-generated-recognizer-i)
uses one FIRST summary law in its prefix and suffix strategies.

## Guarded composition

| State and guard | Transition and outcome |
| --- | --- |
| `Unadmitted`, input and authority are available | Check shape, ownership, revision and extent in component order. A failure returns the corresponding diagnostic or declines to the ordinary path where specified. |
| `Admitted`, the reference route or a proved strategy is selected | Produce a value, summary or private candidate. Settle the required work and first-error order. Release joined workers before dropping borrowed state. |
| `Prepared`, the operation is read-only | Return the owning result or the borrow permitted by the API. The observed owner remains unchanged. |
| `Prepared`, the transaction may publish | Retain the checked predecessor and validate any rebase. File mode must cross its persistence boundary before publication. Owner transfer is performed by the component with publication authority. |
| `Prepared`, publication rejects or persistence becomes indeterminate | Preserve the earlier admitted state on a recoverable failure. Use the existing poison/reconciliation transition after an indeterminate outcome. |

## Refinement by component

| Scope | Composition law | Guard, observation and verification |
| --- | --- | --- |
| Lexer, parser and binder | Token and operand sequences concatenate in encounter order. Reversing a determined comparison reflects its relation. | Borrow only admitted input. Preserve token consumption and first diagnostic, including byte offsets. Bind each call against its own parameters and live catalog. See [frontend](frontend-tooling.md), [token text](parser-token-text.md) and [execution](execution-algebra.md). |
| Scalars, keys and relational execution | Exact scalar comparisons define ordered key components. An admitted tuple compares its first differing component. SQL verdicts combine on the three-valued chain. A slice of a slice composes over the clipped interval. | SQL row NULL policies, physical key admission, ordering and checked work stay explicit. Check results, visited prefixes, errors and slice debit. See [scalar values](storage-foundation.md#immutable-scalar-values), [composite keys](composite-primary-key.md) and [SELECT ordering](select-ordering.md). |
| Catalog, delta and column base | Logical rows are the concatenation of the base and visible delta in encounter order. A copied owner keeps that sequence. Nullable BIGINT summaries compose over range partitions. | Changes prepare private blocks. Count-only catalog validation agrees with encoded size. Unsigned summary addition preserves modular bits, and SQL SUM retains its own overflow obligations. See [delta rows](delta-row-directory.md), [column statistics](column-statistics-pruning.md) and [catalog size](catalog-size-reuse.md). |
| Transactions and publication | Writes overlay only their admitted table set. Disjoint overlays yield the same table contents when both dependencies and global guards admit them. Extent-only rebase applies the private change to the live extent. | Generations, acknowledgements and conflicts stay ordered by the commit authority. Equal table contents do not identify generation sequences. Check stale readers, failed writes, retryable failures and indeterminate outcomes. See [writer merge](concurrent-table-writers.md) and [catalog extent](catalog-size-reuse.md). |
| Worker scheduling and reductions | Disjoint intervals concatenate to the admitted range. Their private outputs can be combined in logical order after acknowledgement. | Observe cancellation and completion before releasing borrowed inputs. Integer checked partial sums and approximate arithmetic require their own proofs. See [engine concurrency](engine-concurrency.md), [adaptive admission](default-parallel-admission.md) and [parallel SUM](parallel-bigint-sum.md). |
| Storage, index, memory and VFS | Index splits preserve ordered entries and child bounds. Fixed-width fields retain canonical byte order. CRC composition follows segment order and length. A redo overlay selects the checked replacement for an updated page. | Bounds and page identity precede I/O. Allocation, pin ownership, write ordering and the first checked failure remain observable. See [foundation](storage-foundation.md), [V3 index insertion](v3-primary-index-insert.md) and [V3 file recovery](v3-file-foundation.md). |
| Darwin, CPU and Metal | A native primitive refines the same scalar or byte result over its admitted range. | Cap batches and validate representation, tails, ownership and fallback. Separate native timing, RSS and durability from equivalence. See [platform boundary](platform-boundary.md) and [native performance](native-performance-invariants.md). |
| CLI, build and verification tools | CLI commands compose on the session owner and accumulate reported failure as a sticky Boolean. Tool stages consume checked artifacts with their recorded provenance. | Preserve explicit transaction closure, output ordering, exit status, rejected input and prior publication on stage failure. See [CLI](cli-session.md) and [frontend tooling](frontend-tooling.md). |

Bounds are local to the component models. For disjoint work, count the input
and emitted output once, then add preparation, checked merge, allocation and
I/O separately. Caps apply before any expensive work when the diagnostic
order permits it. Failed admission followed by ordinary execution retains
both costs. Native tests, finite executable laws, same-input comparison and
fault or race schedules discharge distinct parts of refinement. The table
defines their relationship across components and carries no proof beyond the
scope of those checks.
