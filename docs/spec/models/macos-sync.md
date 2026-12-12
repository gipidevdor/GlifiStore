# macOS full file synchronization

- Status: prior contract implemented with bounded local evidence; qualification open
- Requirements: GFS-MACOS-001, GFS-PLATFORM-001, GFS-STORAGE-001
- Decision: [ADR 0009](../../adr/0009-macos-full-sync.md)
- Composition: [platform boundary](platform-boundary.md),
  [Native VFS model](storage-foundation.md#native-file-and-vfs),
  [V3 recovery and faults](v3-file-foundation.md)

Use `M=(Q,D,Sigma,->,Q0,Inv,Out)` from the
[operational-model contract](../operational-model-v1.md). This prior model changes
the selected macOS file synchronization request, not the commit or wire format.
Its invariants and refinement obligations are not discharged merely by writing
them down or running a finite test campaign.

## States, modes and transitions

`Q={Owned,Requesting,Completed,Failed}`; `Q0={Owned}`. `D` contains a live externally
serialized native owner, its descriptor, pending earlier file effects, the
selected request, native return value/`errno`, and any logical fault-observer
state. `Modes={macos_full_file,darwin_directory}` is
orthogonal to device, filesystem and processor. `Sigma` consists of the logical
sync call and returned native outcomes. `Out={ok,err(io)}` at this boundary;
the surrounding storage protocol determines whether `io` becomes `indeterminate`.

| Transition | Guard, effect and outcome |
| --- | --- |
| Owned -> Requesting | Live handle, admitted macOS target: issue `fcntl(fd,F_FULLFSYNC)`. Apple documents this command as including the file's `fsync` work and then requesting the device cache flush. No preceding `fsync` is required by this refinement. |
| Requesting -> Requesting | Native failure with `errno==EINTR`: repeat the same full request on the same descriptor. No success is published and no weaker operation is selected. Repeating the request must not introduce a new file-data mutation. |
| Requesting -> Completed -> Owned | Native return is not `-1`: return `ok`. The abstract completed operation includes the selected request; it does not assert qualified physical persistence. |
| Requesting -> Failed -> Owned | Native return is `-1` and `errno!=EINTR`: return `err(io)` naming the full synchronization operation. Existing data/metadata effects may already have occurred; no rollback is inferred. |
| Stateless directory request | Darwin opens the containing directory, calls `fsync` with its existing `EINTR` retry, closes the descriptor and preserves a checked failure. This distinct request does not inherit full-file-flush or physical directory durability claims. |

The full sync loop has the existing native I/O retry policy: OS calls may block,
and an indefinite stream of interruptions does not imply a bounded completion
time. This change adds no lock-free or wait-free progress claim. The caller keeps
the descriptor alive and does not close, reuse or operate on it concurrently.

## Invariants and refinement obligations

**[I]** identifies implemented behavior and exercised predicates at the accepted
source revision; it is not a universal invariant/refinement proof. **[P]** marks
remaining proof or qualification obligations. Native execution evidence below
is macOS-specific. The current [Apple-only admission](apple-only-admission.md)
removes the historical non-Apple source paths.

- **MACSYNC-1 [I]:** on macOS, file sync can return `ok` only after a successful
  `F_FULLFSYNC` request; unsupported/failed requests never fall back to `fsync`,
  a barrier or a successful no-op. Missing SDK support is a compile failure.
- **MACSYNC-2 [I]:** an `EINTR` result repeats only the full request and preserves
  live descriptor ownership. Every other native failure maps to `io`; failure
  does not imply that no earlier effect reached the OS or storage device.
- **MACSYNC-3 [I]:** compiled descriptors identify the selected operation:
  macOS file sync is `full_fsync`; Darwin directory sync remains the separate
  `fsync` operation. Descriptors are not serialized.
- **MACSYNC-4 [I]:** this sync refinement preserves the selected `.gsdb`/WAL
  encoding, commit/recovery call order and common logical before/after observer
  boundaries. An `after` event is
  emitted only after the selected native request succeeds. Failure before/after
  the logical boundary retains the existing poison/outcome interpretation.
- **MACSYNC-5 [P]:** no claim equates native success with universal power-loss
  protection. Directory metadata persistence, device/driver compliance,
  unsupported filesystem/device behavior, all native fault schedules and
  physical power removal remain separate qualification obligations.

## Executed verification and remaining scope

The [current native V3 verification](../../../engineering/evidence/native-v3-storage-gaps-local-2026-12-12/README.md)
includes commit and recovery fault witnesses. The
[original native synchronization campaign](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence/page-wal-v2-local-2026-11-29/README.md)
retains the specific injected retry, terminal error and fallback observations.
Native signal timing, full syscall-path coverage and physical power-loss
qualification remain open.
