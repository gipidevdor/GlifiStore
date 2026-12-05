# Fused same-length CRC32C difference

- Status [I] implemented after prior model review, 2026-12-01
- Requirements [GFS-STORAGE-001, GFS-PAGE-WAL-001 and GFS-PLATFORM-001](../../../engineering/project.json)
- Authority [snapshot checksum selection](snapshot-checksum-selection.md), [same-extent page commit](same-extent-page-commit.md), [Apple platform boundary](platform-boundary.md)
- Scope `src/platform/snapshot_checksum.cpp`, private checksum declarations and the existing snapshot replacement path

## Borrowed input and result

The private operation borrows two complete live spans of equal length from
the snapshot preparation caller. No write can race either borrow. The spans
may alias or overlap. Their length is admitted by the same-extent or
fixed-width snapshot protocol before the call. Equal length is an internal
caller precondition. Violating it is diagnosed by a debug assertion. An
empty pair has a zero result.

The initial raw remainder is zero. Each step consumes the XOR of the next
admitted bytes, and then advances the reflected Castagnoli recurrence. The
result is the raw remainder with no final complement. For equal lengths the
old and new checksums have the same contribution from the initial state.
Their final complements cancel under XOR. The raw remainder over the
bytewise differences therefore equals the XOR of the existing two complete
checksums. Advancing this remainder across the unchanged suffix and XORing
it into the current checksum has the existing same-extent meaning.

| State and event | Guard and postcondition |
| --- | --- |
| `Admitted` | The equal-width spans are live. Start at offset zero with raw remainder zero. |
| `Processing` | Advance over admitted byte words. In the native little-endian arm64 mode, load each word from both operands and XOR before CRC32C. Use the existing independent lanes and fold factors on full groups when the compiler admits polynomial multiply. The portable mode advances the reference byte recurrence directly. |
| `Returned` | Both spans have been consumed. Return the raw difference. No memory, borrow or state survives the call. |

## Invariants and refinement

Each operand load lies in its span, independent of alignment. Native
words use the same unaligned-safe loads and byte order as the ordinary
checksum. The shared group reduction observes only the XOR word stream
and the incoming remainder. Short suffixes use the exact available
eight-, four-, two- and one-byte operands. The implementation borrows the
spans synchronously, needs no destination buffer, and has no allocation,
later callback or I/O.

The caller retains the existing replacement extent, generation, suffix
advance, WAL, publication and failure rules. The result preserves every wire
byte, with the same initial and final conventions. The ordinary and logical-zero checksum paths retain their existing
raw state and complement. Compiler feature admission and generic Apple
target support follow the existing checksum adapter.

Refinement witnesses compare the fused result with the XOR of two
independent complete checksums and a bitwise zero-state oracle. Cover empty,
identical and overlapping input, mismatched operand alignments, all serial
word widths, the native group boundaries and complete page extent. Compare
the modified snapshot path with persisted bytes and recovery oracles. Retain
paired native observations for the two-checksum reference and fused kernel
on the admitted host before claiming a default speedup. Measurements cover
checksum preparation separately from synchronization. They do not prove
physical durability or performance on another processor.

Native foundation tests compare all serial tails, both fold group sizes,
separately unaligned operands ending at allocation boundaries, overlap and
identical operands. The compile-time portable fallback also passes the
same suite when the CRC feature macro is disabled for that test build.

## Bounded checksum reuse for a complete successor

This refinement starts after complete-snapshot admission and page discovery
under the exclusive file owner. At this point the live cache and healthy root
describe the same logical payload. Discovery has either joined all page workers
successfully or completed the serial comparison. Its ordered page list contains
exactly the changed canonical images.

| State and guard | Transition and outcome |
| --- | --- |
| `Discovered`, a parallel checksum completed successfully | Use its ordered fold as the prepared target checksum. |
| `Discovered`, equal logical extents and no more than eight dirty pages whose full-page extent is at most one eighth of the payload | Borrow both admitted logical slices for each listed page. XOR their suffix-advanced differences into the cached root checksum. An empty list reuses that checksum directly. Enter `Prepared` with the resulting checksum. |
| `Discovered`, any other extent or density without a completed checksum | Compute the ordinary CRC over the successor's logical bytes and enter `Prepared`. |
| `Prepared` | Send the target descriptor and the existing ordered page list through the same WAL writer. The caller adopts the owned payload only after successful retirement. |

With equal extents, equality of canonical images implies equality of their
logical bytes. Thus every changed byte lies in one admitted page slice.
Each slice ends at its own logical end, including a partial tail. The
unchanged suffix length follows from the admitted successor extent minus
that end. The equal-length XOR identity and linear suffix transform above
then compose over disjoint page slices to produce the complete CRC. This
uses the cache from the current healthy descriptor and reads the private
successor only while its borrow is live. It introduces no allocations,
executor submissions, file effects or new recoverable failures.

Let `B` be the logical payload size, `P` the page size and `D` the number
of changed pages. Without a trusted dirty hint, discovery must inspect both
full payloads in the equal case. Reuse adds `O(D * (P + log B))` work to
discovery and keeps the existing `O(D)` page list. Its guard caps additional
logical slice reads at `B / 8` per operand. A declined attempt is a constant
number of size comparisons and performs no delta work before the ordinary
checksum. Retained space, ordered writes, WAL and recovery are those of the
original commit. Verify independent whole-payload CRCs and exact reopened
data for an unchanged commit, a sparse set with a partial tail, a dense set
just above admission and an extent change. Measure the complete preparation
and raw durable commit on matched bounded inputs.
