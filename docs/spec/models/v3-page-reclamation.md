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
| Inspecting the base | Read and validate every edge needed to establish the physical live set. Record qualified physical IDs in a private census. A failed scratch append disables further recording but the checked walk continues. | The first graph error retains precedence. If the walk succeeds, report any census preparation error before inspecting candidates. |
| Inspected base | Merge one bounded address band at a time into a bitmap. Reject inconsistent private transfers. Visit absent addresses in ascending order and exclude the current RootSet, predecessor and existing Reserve coordinates. | A private plan chooses the same lowest absent addresses as a complete resident bitmap. With no available address, keep the same generation. |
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
table count, schema and individual value bytes. An extent of at most
131,072 IDs uses one memory bitmap page and needs no scratch file. Larger
extents divide into at most 16 contiguous physical bands. Each band has
one lazily acquired 16 KiB append window. A full window is staged only
when another ID reaches that band. Its checked little-endian IDs, band
ordinal, backward page link and checksum form a private scratch page.
Windows append to the existing unlinked staging owner, which allocates no
disk bytes for a band with at most 4,093 recorded visits. Duplicate IDs
are allowed and merge by idempotent bit set. No scratch page or census
address selects a home-file offset.

After the checked walk, a band uses at most 32 bitmap pages. It consumes
its resident tail and its own earlier staged pages, with each backward
link strictly decreasing and the exact per-band page count retained by
the private owner. Validated physical IDs set bits only inside their own
band. The candidate scan skips filled bitmap words and stops when the
bounded output is full. Let `R` be the reached references and `A` the
physical extent of the bands initialized for selection, including the
whole final band. The census costs `O(R + ceil(A / 64) + C log(1 + C))`
work for up to `C` checked or selected absent coordinates. Protected and selected IDs are
both bounded by the fixed RootSet credit cap plus the two root witnesses.
At most `floor(R / 4,093)` 16 KiB scratch pages are each written and read
once, independent of graph fragmentation. The maximum private file extent
is 16 MiB. The census uses at most 256 KiB of append windows, 512 KiB of
bitmap, one 16 KiB transfer page and constant per-band counters, apart
from the existing typed graph walk. Empty bands need no append window.
Neither the census buffers nor its unlinked file survive preparation.

Live admission and replay prove nonintersection against the bounded
ordered old-address set, with at most 256 reclaimed addresses or 255
when the target also rotates the preceding RootSet. The proof never
reads a purported dead page to establish its absence. Live maintenance
may reuse the exact selection proof described below. An ordinary raw
commit or replay independently traverses the graph.

## Reuse of the live census

[ADR 0080](../../adr/0080-v3-reuse-live-reclamation-census.md) refines
the successful live maintenance route. The native file owner holds the
exclusive main and WAL handles and the caller retains serialized mutation
authority for the whole operation. Take the exact checked base anchor and
RootSet as immutable local values. Inspect every graph edge and select
the lowest absent addresses from that same base census. A successful
selection forms a private synchronous proof carrying the native owner,
complete base descriptor and RootSet, and the exact sorted selected ID
prefix. No other API can supply this proof. It names no persisted data
and outlives neither its local candidate sequence nor its file owner.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Healthy owner, complete successful inspection and selection | Bind the exact owner, base anchor, base RootSet and nonempty selected sequence. | A private proof of absence for precisely those IDs. A graph or census error returns in the original order, without forming a proof. |
| Private proof, immutable images encode the successor | Run ordinary commit descriptor, quotas, frame locations, consumed credit and retained Reserve checks, read the target boundary, and recheck the participant horizon. | The original checked transition or pre-arm error. |
| Reclamation admission, exact proof owner, anchor, RootSet and reclaimed frame IDs match | Verify the ordinary maintenance-only frame and target credit geometry. Discharge graph nonintersection by the successful private selection. | The same valid physical maintenance transition with no second graph read. |
| Proof absent or any comparison declines | Perform the existing shape and independent graph nonintersection verification. | Original success, first error or rejection. |
| Arm and install | Use the ordinary durable commit authority with the read gate retained. | Unchanged WAL, main and acknowledgement semantics. The proof cannot be reused after commit returns. |
| Complete WAL on reopen | Validate the actual base graph and exact reclaimed frames independently. | A checked recovery transition or ordinary corruption/I/O rejection. |

The census's checked read order and deferred scratch-error precedence are
preserved. The selected ID prefix can only be obtained after every graph
edge has been successfully verified and private census transfers have
passed their existing checks. The immutable committed graph cannot
change under an admitted exclusive owner before arm. A successful proof
has no authority to accept a different target credit or frame set, an
earlier generation, a different RootSet or another native owner. External
writes violating exclusive file ownership are outside that contract.

[Incremental table reachability](v3-incremental-reachability.md) extends
the live traversal with bounded exact-owner subgraph witnesses. Actual
catalog and descriptor pages are reached on every maintenance call.
Unchanged tables can contribute previously checked physical IDs and their
original logical read count. A durable overwritten address invalidates
intersecting witnesses; raw commit and complete recovery independently
traverse the actual graph. The selected address sequence and protected
horizon retain the same contract.
The optimization eliminates a redundant physical read of immutable
bytes, including an I/O failure that could occur solely during that
unperformed read. The initial reached read still propagates its actual
failure and no further admission or writes occur. Recovery retains an
independent physical traversal in every case.

For `R` reached graph references, one live maintenance transition formerly
read and checked `2R` graph pages after successful candidate selection.
It now reads and checks `R` with a matched proof. The candidate prefix and
RootSet comparison add at most `O(C)` comparisons and bounded local
metadata for `C <= kRootCreditLimit`, with no additional scratch I/O.
Other boundary, Reserve, WAL and main operations and their quotas still
apply. A declined proof or raw commit retains the existing extra graph
walk. Overall worst-case computation remains linear in the reached graph
and initialized census bands, and sparse or fragmented input uses the
existing bounded address bands and output limit. The current live census
contributes at most 4,194,304 graph reads, with an independent ordinary
proof having the same cap.

Compare identical successful live and raw maintenance publication bytes,
reached malformed catalog content, a forged reachable Reserve transition
under raw commit and complete replay, retained participants and the
existing after-arm synchronization/partial-write failure matrix. Qualify
latency and residency on the same live graph, selected address sequence,
native build and durability settings in the actual preceding revision
and candidate. Separate graph work from durable transport and reclaim
only an identical number of addresses.

Witnesses must cover a live older reader, released reader, shared content,
old catalog and row/index/overflow addresses, segment overlays, quota
rejection, incomplete and complete redo, malformed proof pointing at
reachable content, and consumed credits reused by SQL. A test must observe
unchanged logical results and the exact previously committed bytes or
successor bytes through publication and recovery. Storage-device power
loss and an automatic background maintenance policy remain unqualified.
Additionally exercise the memory window limit, band and word boundaries,
duplicate and reverse-order visits, a partial private append, and the same
lowest available addresses as a complete bitmap on a fragmented extent.

## Separate physical release

[Explicit sparse deallocation](v3-unreachable-space-release.md) applies a
stronger union proof over the actual stable anchor pair after checkpoint. It
can leave absent bytes physically sparse without conferring any new addresses.
The ordinary Reserve transition can still publish an independently certified
absent coordinate after its previous image has become a hole. Neither a hole
nor any previous page bytes authorize that durable transition.
