# Contiguous V3 TEXT overflow

This refinement of [typed row values](v3-row-values.md),
[overflow leaves](v3-overflow-leaf.md) and
[page reclamation](v3-page-reclamation.md) changes the representation of
the chunk address sequence for an eligible large TEXT field. The checked
logical TEXT bytes, row identity, column type and version remain the same.
See [ADR 0079](../../adr/0079-v3-contiguous-text-overflow.md).

## Checked representation and admission

A row with an ordinary inline cell stream (record mode 0) may encode a
TEXT cell with tag 14. The tag is followed by the same 24-byte descriptor
geometry as tag 5: little-endian logical length and a qualified page
reference, with the reference naming the first chunk of a consecutive
run instead of an overflow-index page. The logical length L is greater
than the inline TEXT limit, fits the declared column and TEXT limit, and
obeys the ordinary row byte admission. Let C be the existing
`kOverflowChunkBytes` capacity and K = 1 + floor((L-1)/C) the chunk count.
The first reference has a positive page ID and birth. Its birth equals
the row page's birth, and its K consecutive IDs lie strictly before the
row page ID. The checked difference between the row page and first ID
bounds K before any addition or I/O. Each derived reference has the same
birth and the ordinal's exact physical owner is still verified from its
ordinary chunk envelope and body.

The new mode is restricted to TEXT without an externally stored unary
primary index key. A whole-row overflow stream and a primary TEXT key
retain tag 5 or the existing external-stream mode, preserving their
physical index bindings. A row containing compound-key values continues
to use the ordinary logical key verification. A malformed new descriptor
is rejected at its usual cell position. A previously valid tag 5 always
follows its ordinary checked index, including fragmented references.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Private checked source row | Measure the same logical cell stream. For a non-indexed large TEXT field in an inline row, ask the existing ordered allocation owner for the first and last of K prospective chunk destinations. Admit the run only when both are valid, their births agree and their difference is K-1. A rejected optional lookahead chooses the ordinary indexed path, which settles its original append and failure order. | Contiguous or indexed preparation with the same logical row and extent. |
| Contiguous preparation | Emit ordinary complete chunk pages in ascending ordinal order. Confirm each actual destination equals the admitted first reference plus its ordinal. Publish no index page. Bind the row descriptor to the exact run and containing row page before encoding. | A checked private row descriptor and complete chunk images, or definite rejection. |
| Indexed preparation | Emit the ordinary checked chunk sequence and its index. Primary index external key witnesses always refer to this actual indexed form. | Original checked physical representation. |
| Read inline cell | Validate tag, declared type, length, row role and exact run coordinates before allocating logical output. Deduct the same encoded stream and TEXT byte charges. Resolve every derived chunk in ordinal order with the ordinary reference, envelope, CRC, owner and extent checks. | Exact owning TEXT or the reached ordered failure. The empty index transfer is absent from the physical page-read count because no such page exists. |
| Native bounded contiguous transfer | Lend the checked run as the existing chunk-sequence view, derive each reference in O(1), and use its ordinary bounded checked read windows. A declined or failed speculative window returns to the ordinary scalar reach order. | Same value bytes and each reached chunk's page admission, with no index I/O. |
| Generic read, graph walk or reclamation census | Follow the same derived references through the caller's checked page reader. Verify each complete chunk even when the caller uses only its ownership edges. | Exact reachable physical addresses and value verification. No chunk can be reclaimed while referenced by an admitted owner. |
| Commit or rejection | Use the same private full after-images, allocation, WAL, publication and retained-snapshot contract. | Ordinary definite rejection, acknowledged successor or indeterminate armed failure. |

## Bounds and verification obligations

For a value of B bytes and K = ceil(B/C) chunks, the lower bound is
O(B) byte transfer and verification. The contiguous mode requires O(K)
planned and checked chunk operations, O(1) retained address metadata
and no separate index image, allocation or read. The indexed fallback
retains its O(K) checked references, bounded by `kMaxOverflowChunks`, and
unchanged physical admission order. Optional selection uses two checked
address calculations. Its failed attempt has constant additional work
before the ordinary path. The row codec retains the same descriptor size
and logical decoded byte budget. Native read-ahead uses its existing
bounded scratch, with generic reads using a single checked page image.
Fragmented inputs and wide externally carried records remain bounded by
the existing field and stream constraints. Index and chunk CRCs and the
ordinary full page, WAL, commit and replay quotas still apply to every
emitted page.

For the measured 128 KiB TEXT records, eight full 16,280-byte chunks and
one 832-byte tail require nine 16 KiB chunk pages. Eliminating the additional
16 KiB index reduces the physical extent by one page per admitted field.
At 8,192 such values this is 128 MiB of removed index pages before any
reuse or file-allocation effects. Shared short chunk tails require a
different ownership and packing model.

Exercise independent tag 5 and 14 bytes, exact declared length, first
and last coordinates, mismatching birth, non-TEXT and primary-key shape,
external row stream, fragmented allocation fallback and preserved index
bytes. Verify exact logical value and first error with a constrained byte
budget, a small page allowance, malformed or missing reached chunks,
wrong owner and ordinal, bound native and generic readers, and durable
reopen. Check reachability and reclamation with a retained predecessor,
release and later reuse. Preserve ordinary prepared/WAL and after-arm
fault semantics. Retain the full native matched measurement across
small, overflow and fragmented controls before qualifying the default.
