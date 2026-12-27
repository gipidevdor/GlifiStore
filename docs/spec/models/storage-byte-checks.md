# Checked storage bytes

- Status: implemented after prior review on 2026-11-29
- Requirements: GFS-PLATFORM-001 and GFS-STORAGE-001
- Authorities [platform boundary](platform-boundary.md), [V3 wire format](../storage-v3.md) and [storage checksum](storage-checksum-selection.md).

The checksum and padding predicates borrow immutable V3 wire bytes for the
duration of each checked read. The owning decoder keeps its error order.

## Modes and guarded transitions

The owner admits a readable span first. Each step consumes part of that
checked span or produces a predicate result.

| Guard | Action and result |
| --- | --- |
| Checksum on an admitted anchor, page or WAL record | Use the Castagnoli adapter. Substitute zero for the stored checksum field during comparison. The writer emits the little-endian checksum after computing it over the initialized field. |
| Eligible macOS arm64 with at least 64 padding bytes left | Load four readable 16-byte slices, OR their lanes and reject a nonzero lane. |
| Eligible macOS arm64 with at least 16 padding bytes left | Apply the zero predicate to one readable vector. |
| Portable mode or short tail | Check the remaining bytes individually. Empty padding is zero. |

A nonzero padding byte rejects regardless of alignment or lane. Each native
load stays within its admitted extent. The helpers allocate nothing, retain
no borrow and perform no I/O. The file owner controls publication, error
precedence and recovery.

The [Foundation tests](../../../tests/foundation_tests.cpp) compare byte
checks with scalar oracles, including misalignment and partial-vector ends.
The [V3 wire tests](../../../tests/paged_wire_tests.cpp) exercise exact
record bytes, corruption and reserved padding.
