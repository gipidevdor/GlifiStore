# Snapshot checksum selection

- Status: implemented, with bounded native equivalence and performance evidence
- Requirements: GFS-STORAGE-001, GFS-PLATFORM-001, GFS-PAGE-WAL-001
- Authorities: [container v2](../storage-v2.md), [ADR 0029](../../adr/0029-apple-only-product.md)
- Reference: portable `core::Crc32c` in `include/glifistore/core/codec.hpp`

The private checksum adapter borrows immutable bytes from its caller for one
synchronous invocation. It owns a 32-bit Castagnoli remainder and a cursor
bounded by the input extent. The reference mode applies on admitted Apple builds
other than little-endian macOS arm64 targets advertising the CRC instruction
feature. That compilation guard admits the native mode per translation unit. An
admitted macOS arm64 target that omits the feature still uses the portable mode.
The public incremental checksum remains available on every admitted Apple target.

| Transition | Guard, action and outcome |
| --- | --- |
| received → rejected | A zeroed range begins past the input or exceeds the remaining suffix. Return `invalid_argument` with the supplied offset before computing endpoints or processing bytes. |
| received → processing | For an ordinary checksum, use the whole span. For a valid zeroed range, consume the prefix, then the same number of zero bytes as the range length, then the suffix. Initialize the remainder to `0xffffffff`. |
| processing → processing | Consume native eight-byte words when at least eight bytes remain, using an unaligned-safe copy and little-endian mapping. Consume trailing bytes singly. In portable mode use the existing table recurrence. Zeroed bytes advance the same recurrence. |
| processing → returned | Return the complement of the final remainder. Empty input returns zero. No reference, pointer or state survives the call. |

After each processing step, the remainder equals the portable recurrence on the
consumed prefix, with logical zero substitution only in the checked range. Word
loads never exceed the extent. The admitted checksum needs no input mutation,
allocation, I/O, lock, target probing or retry. Invalid ranges use the existing
portable error construction. Work is bounded by input length. Kernel selection
does not add a format, alter fault boundaries or change acknowledgement ordering.

Refinement requires byte-equivalence for arbitrary alignment, word boundaries,
empty input, and zero-range segments, with invalid bounds rejected at the same
offset as the portable reference. Native verification compares exact outputs
against the independent bitwise oracle and exercises snapshot wire, recovery
and fault fixtures. Default acceleration requires retained matched native
measurements. Tests and measurements are bounded evidence for the tested target.
