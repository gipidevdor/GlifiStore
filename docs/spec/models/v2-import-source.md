# Offline v2 import source [I]

This model refines the source admission and recovery phase of
[v3 compatibility and cutover](../storage-v3.md#compatibility-and-cutover).
The output is an internal, owning logical catalog and its source locks. The
destination construction, full destination comparison and publication are
separate transitions in the complete migration.

## State and modes

Modes are an absent, empty, incomplete or complete legacy sidecar. The caller
supplies the source path, a trusted existing scratch parent on native macOS
and a scratch byte budget. The caller reserves the source namespace against
uncoordinated rename, link, unlink and raw writes throughout import. Engine
owners cooperate using exclusive native file locks. Symlink file paths are
rejected by existing-file admission. The scratch parent is controlled by the
importing process or its current user.

| State | Guard and transition |
| --- | --- |
| Unopened | Open the existing source main without creating it. Take its exclusive lock, then open and lock the existing sidecar if present. No recovery or native write targets these handles. |
| Source locked | Read both physical extents. Require the v2 main envelope's physical bounds and the v2 sidecar extent cap. Admit copied bytes and their replay-growth reserve within the caller's budget before creating scratch. |
| Capture | Exclusively create a private scratch directory with owner-only permissions. Copy the main and every existing sidecar byte through one fixed-capacity buffer into newly owned files. Close the scratch write handles before recovery. |
| Recover | Open the scratch main using normal v2 admission and recovery. The existing v2 reader validates identity, roots, frames, extent and checksum before accepting a complete logical payload. Recovery may change or create the scratch sidecar. |
| Decode | Accept an empty catalog only at generation zero. Decode any admitted nonempty legacy catalog through its ordinary or paged catalog decoder and require its generation to match the recovered envelope. Drop legacy-only offsets and roots. Close the scratch reader, remove its directory and return an owning catalog with the original file locks. |
| Admitted | The owner supplies a read-only borrow of the recovered catalog. The caller retains the owner through destination validation and publication. Destruction releases both locks. |
| Rejected | Attempt scratch removal and release any source locks. Return a checked error with the original main and sidecar bytes and names intact. Report a failed scratch removal after successful decode as an I/O error. An indeterminate recovery result for the private scratch copy is an import-source I/O error because there is no destination publication to reconcile. |

## Invariants and refinement

- The output includes complete SQL values and schema from the admitted v2
  generations. Existing ordinary and paged decoders own the format checks
  for `GSCAT001`, `GSCAT002` and `GSCAT003`. The source owner does not authorize
  production reads or writes on a migrated destination.
- Source locking follows main then WAL order. An absent WAL remains absent on
  the original source. Opening through the live v2 owner would recover on the
  source and therefore occurs only on the private copy.
- Scratch admission reserves `main bytes + 2 × WAL bytes`. A validated v2
  replay cannot extend main beyond its previous extent by more than the bytes
  in the WAL. Any missing target page requires a full after-image already
  present in that stream. The budget counts file extents and excludes
  filesystem bookkeeping and process memory. The v2 reader retains its own
  payload and row limits.
- Native exclusivity and private scratch ownership exclude cooperating file
  mutations during capture. Resource exhaustion, native lock contention and
  invalid or incomplete inputs retain the existing typed v2 outcomes wherever
  they apply. An unrecoverable process cut can leave a private scratch directory
  for owner cleanup. It has no published database name.

## Traceability and witnesses

The source leg refines `GFS-FINAL-PAGED-HTAP-001` migration obligations and
borrows format validation from `GFS-STORAGE-001`. The implementation is in
[`legacy_import_source.cpp`](../../../src/catalog/legacy_import_source.cpp).
The [source-capture tests](../../../tests/offline_import_tests.cpp) cover missing or
locked files, exact copy budgets and cleanup, ordinary and paged catalogs,
complete WAL on an old main and source bytes intact after acceptance and
failure. Full migration still requires typed destination verification and an
independent namespace publication witness.
