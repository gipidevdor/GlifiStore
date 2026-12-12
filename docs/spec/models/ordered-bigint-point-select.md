# Ordered BIGINT primary-key reads

- Status [I] implemented and locally exercised after prior review.
- Requirements GFS-SQL-001, GFS-TX-001 and GFS-MODEL-001.
- Authorities [in-memory point SELECT](memory-point-select.md),
  [fixed-width commit integration](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/fixed-width-commit-integration.md)
  and [borrowed SELECT input](borrowed-select-input.md).

States are `Bound`, `Locating`, `Projecting`, `Returning`, `Scanning`
and `Rejected`. The bound query, parameters, table and delta rows remain
borrowed from the owning catalog through synchronous query completion.
The physical order witness can come from an existing strictly ordered
in-memory BIGINT lookup or the fixed-width layout on a published ordinary
file catalog. Full catalog encode and decode issue the latter only after
checking that primary-key order is strictly increasing across every row.
The file route uses only this order fact and reads the catalog's own cells.
The [column refinement](column-primary-key-select.md) also admits a
strictly ordered primary key in the immutable base when the delta is empty.

| State and guard | Transition and outcome |
| --- | --- |
| Bound after ordinary predicate, projection, ORDER BY and window binding | Admit the physical order witness only for a delta-only table with a checked non-null BIGINT primary column and value rows. Published ordinary file admission comes from the same pinned catalog used to resolve the table. Paged owners and private file working catalogs retain their existing paths. |
| Locating in ordered rows | Find the first ordinal with key at least the bound key, or after it when an upper endpoint is requested. Compare signed integers directly on sparse inputs. For a nonempty dense range, strict order and unsigned endpoint distance equal to row count minus one prove dense arithmetic. Check endpoint comparisons before computing the unsigned distance. |
| Locating a point equality | For a bound BIGINT equality against the witnessed primary column, the lower endpoint identifies the single possible physical row. Verify equality at that ordinal. Admit only the ordinary streaming projection and existing filtered COUNT shapes. |
| Projecting or charging for a point | Use the existing point SELECT work transitions. Charge the original physical prefix before projection and the suffix unless FETCH terminates at the hit. A miss charges the original scan. Filtered COUNT charges predicate work before evaluating its cardinality. |
| Bound with absent witness or unsupported shape | Keep the ordinary path and diagnostics. NULL comparisons, differing domains, mixed or unproven column input and the paged lookup retain their existing admission. |

An empty sequence has both endpoints at zero. For a nonempty sequence
an endpoint is always in the closed interval from zero to the row
count. In the dense case a key between the endpoints has unsigned
distance strictly below row count. The upper endpoint can therefore
add one without overflow. Sparse search never increments the bound key.
Maximum row count bounds the existing three-step predicate work charge
and no scan thread borrows the witness. Checked failures preserve their
precedence, including projection failures and the final parameter-count
check. Both paths use the existing result owners and storage format.

A published snapshot remains valid when another writer publishes a new
generation. The new reader must never interpret an inherited fixed
layout as order evidence for a private working catalog after key
mutations. For file reads this is an admission distinction between
published and working owners. No witness is created, copied or persisted
by the new read route.

Compare exact results and diagnostics before and after reopen, including
signed extremes, sparse key gaps, empty input, a reversed comparison,
OFFSET, FETCH and work failure. Check a preexisting snapshot under a
later generation and a private key edit that reorders physical rows.
Retain paired native Release observations for a large ordered keyed file
and include small input and unordered or mixed-layout fallback controls.
