# Storage checksum selection

- Status: implemented, with bounded native equivalence and performance evidence
- Requirements: GFS-STORAGE-001 and GFS-PLATFORM-001
- Authorities: [V3 wire format](../storage-v3.md), [ADR 0029](../../adr/0029-apple-only-product.md)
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
| processing → processing | Consume native eight-byte words when at least eight bytes remain, using an unaligned-safe copy and little-endian mapping. Consume the remainder in available four-, two- and one-byte words in that order. In portable mode use the existing table recurrence. Zeroed bytes advance the same recurrence without a memory load. |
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
against the independent bitwise oracle and exercises paged wire, recovery
and fault fixtures. Default acceleration requires retained matched native
measurements. Tests and measurements are bounded evidence for the tested target.

## Independent hardware lanes [I]

On the little-endian macOS arm64 native path with both CRC and the
polynomial-multiply intrinsic admitted by the compiler, consume full
1,024-byte groups followed by full 256-byte groups. Each group uses four
equal contiguous lanes. The first lane starts at the incoming raw
remainder and subsequent lanes start at zero. Each lane consumes its own
words in increasing address order. Once the group is exhausted, multiply
the first three raw lane remainders by separate fixed carryless factors,
XOR their products, reduce once through an eight-byte CRC instruction
starting at zero, and XOR the fourth remainder. The resulting raw state
is the input to the next full group or serial suffix. Any shorter suffix
uses the serial transition. Gates need no allocation, locks, probing or
changes to the caller's lifetime and byte-order contracts.

Let `Z(n, r)` advance raw remainder `r` by `n` zero bytes. For a lane
with `n` bytes following it, the carryless factor is `Z(n - 8, 1)`.
Every factor has 32 bits and every carryless product fits within 64 bits.
By ordinary coefficient order, if `R` reverses 32 bits, the 64-bit reversal
of a product of two 32-bit operands equals `x * R(a) * R(b)`.
The CRC of that reflected product starting at zero reduces the ordinary
product with another factor `x^32`. The chosen factor contributes
`x^(8n - 33)` modulo the Castagnoli polynomial, leaving precisely the
`x^(8n)` shift needed to concatenate the lanes. XOR and reduction are
linear. This construction preserves the incoming remainder on incremental
calls, with final complement applied by the existing callers.

Refinement requires exact equality with the portable reference at group
boundaries, multiple complete groups, unaligned extents, arbitrary
incremental prefixes and checked zero substitution. Native paired
observations compare this mode directly with the serial hardware kernel
on header, page, frame and payload extents. [Matched native observations](../../../engineering/evidence/native-crc32c-local-2026-11-30/crc32c-folded-reproduction.txt)
