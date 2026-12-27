# ADR 0049 — Borrow checked image windows during live V3 commit

Accepted on 2026-12-12 for GFS-STORAGE-001.

The public V3 writer already owns immutable after-images and verifies each
page before arming. A live commit uses those images for both WAL and main
transfers. The WAL holds the same checked redo sequence and is synchronized
before any home page changes. Recovery continues to read and validate the
persisted WAL. Live installation does not reread WAL bytes that it has
just supplied from the same immutable owner. This relies on the native
exclusive-handle and completed-transfer contract.

Scratch-backed installation and recovery reread and check the actual
WAL. Contiguous verified after-images can share a positional transfer
inside one existing read window. This uses the same prefix semantics
and synchronizations as the live path. Failed reads and checked
rejections keep the original ordered progress described in the model.
An admitted large scratch-backed plan may reuse one bounded private
transport buffer across page admission, WAL writing and actual WAL
installation. Exhaustion keeps the existing smaller windows. A rejected
large grouped read settles the corresponding previous-sized windows in
ordinary order before selecting its failure. The persistent contract and
the recovery path remain unchanged.

The live writer and complete WAL inspection use the verified frame CRC
to advance the ordered footer checksum by a fixed linear transform.
Staged installation and WAL inspection also derive the embedded page CRC
from the current verified frame CRC and prefix. The common page decoder
checks the derived residue against the stored page checksum.

Use the existing checked positional slice API with a fixed maximum window.
Wave boundaries are transfer boundaries only. Before a successful return
the two anchors are synchronized and the WAL is retired in the same order.
An interrupted slice may transfer a prefix and leaves the owner
indeterminate under the ordinary file contract. The
[operational model](../spec/models/v3-bulk-commit-transfer.md) defines
the refinements and verification witnesses.
