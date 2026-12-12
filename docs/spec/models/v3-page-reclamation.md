# Reclaiming unreachable V3 pages

- Status **[I]** for explicit file maintenance and checked redo
- Requirements `GFS-FINAL-PAGED-HTAP-001` and `GFS-TX-001`
- Decision [ADR 0058](../../adr/0058-v3-page-reclamation.md)
- Composition [V3 file](v3-file-foundation.md), [RootSet retirement](v3-root-set-retirement.md),
  [Reserve credits](v3-durable-reserved-credits.md) and [root ownership](v3-file-root-ownership.md)

## Authority and state

A native owner holds the checked base anchor and RootSet, the exclusive
file pair, the root registry and the page-pin budget. Maintenance uses the
same writer serialization, anchor and WAL authority as SQL changes. It
changes the physical allocation and published generation while preserving
the exact typed catalog and all reachable content bytes.

The base catalog graph starts at the selected RootSet's catalog reference.
Every followed edge must match the exact database identity, address,
birth and role. A checked traversal visits the catalog identities, names,
descriptors, schemas, row directories, live record slots, indexes and
overflow extents. It visits all column storage named by a segment even
when a newer row overrides a corresponding logical value. The active
RootSet, its predecessor witness and existing Reserve IDs are separately
protected. The arbitrary bytes of an already unreachable address supply
no reclamation authority.

The owner may start only if no epoch older than the current base and no
raw page pin remain live. A retained current epoch is safe because its
entire graph is protected. Root acquisition is serialized at the file
boundary. Continued use or release of an already acquired current owner
does not enlarge the protected graph.

## Guarded transitions and outcomes

| State and event | Guard and action | Successor and outcome |
| --- | --- | --- |
| Healthy, request maintenance | Validate base health, publication capacity, participant horizon, byte quotas and traversal limits. | A checked rejection leaves both durable files unchanged. An empty extent or a full Reserve list can report no work. |
| Inspecting the base | Read and validate every edge needed to establish the physical live set. Mark its pages and exclude current RootSet, predecessor and Reserve coordinates. | A private plan chooses the lowest absent addresses up to the remaining quota. With no available address, keep the same generation. |
| Preparing a nonempty plan | Encode one canonical empty Reserve envelope at each selected address with the new birth, and one successor RootSet carrying the sorted union of old and proposed Reserve IDs. The catalog reference is identical to the base reference. | Private after-images and target anchor. Frames for ordinary SQL mutations remain outside this transition. |
| Admit or recover a maintenance WAL | Check ordinary identity, ordering, extent and successor rules, the exact old-address Reserve set and the exact successor credits. Prove those addresses are excluded by the checked base graph. Recheck live horizons before arming on the original owner. | A valid complete log uses the ordinary install sequence. Pre-arm rejection preserves main and WAL. |
| Install and publish | A synchronized complete WAL precedes every home write. The ordinary two-anchor sequence and WAL retirement then apply. | Success publishes unchanged logical contents and the new allocation credits. After-arm failure remains indeterminate. |
| Reopen after interruption | An incomplete WAL has no write authority. Complete WAL proves the old Reserve frames against the base graph before redo. The original owner and its pins do not survive reopen. | Replay the same target or preserve the rejected files. Partial or complete installation of dead pages does not invalidate the base graph proof. |

No maintenance frame modifies an active content address. The base RootSet
remains readable throughout redo. Any optional reuse of its own predecessor
follows the existing RootSet-only rule. Maintenance can certify arbitrary
unreachable page roles, including pages formerly shared by several
generations, once their actual remaining edges and reader owners are gone.
New Reserve credits confer only the existing checked allocation permission
on the next committed generation.

For SQL assembly, a dense writer consumes the ordered prefix of checked
credits before extending the contiguous tail. Every emitted frame uses
the new birth. The frame count charges both sources and the physical
high water changes only for the tail. The target drops the exact consumed
prefix. With a nonempty starting credit list, a dense plan allocates its
RootSet in that same sequence. Predecessor-only rotation remains available
when the starting list is empty. A sparse plan whose typed builders require
tail destinations can consume a single Reserve for its RootSet. This keeps
all old frames before the new tail in the ordinary WAL.

## Bounds and refinement obligations

The maintenance profile admits at most 67,108,864 physical page IDs and
4,194,304 checked page reads in one graph traversal. It bounds tree depths,
table count, schema and individual value bytes. The census uses one bit
per physical address plus one word for alignment. It visits the admitted
edge stream, scans the bitmap up to the last selected address and releases
the bitmap before commit. Live admission and replay prove nonintersection
against the bounded ordered old-address set, with at most 256 reclaimed
addresses or 255 when the target also rotates the preceding RootSet.
The proof never reads a purported dead page to establish its absence.

Witnesses must cover a live older reader, released reader, shared content,
old catalog and row/index/overflow addresses, segment overlays, quota
rejection, incomplete and complete redo, malformed proof pointing at
reachable content, and consumed credits reused by SQL. A test must observe
unchanged logical results and the exact previously committed bytes or
successor bytes through publication and recovery. Storage-device power
loss and an automatic background maintenance policy remain unqualified.
