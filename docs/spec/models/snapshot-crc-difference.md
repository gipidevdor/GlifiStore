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
