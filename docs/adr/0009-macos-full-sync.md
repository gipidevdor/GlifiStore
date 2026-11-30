# ADR 0009: Require the macOS full file synchronization request

- Status: accepted; native request and bounded local verification implemented
- Date: 2026-11-29
- Requirements: GFS-MACOS-001, GFS-PLATFORM-001, GFS-STORAGE-001
- Prior model: [macOS synchronization](../spec/models/macos-sync.md)
- Refines: [ADR 0007](0007-macos-first-platform-boundary.md)

## Context

Before this decision the macOS reference backend implemented logical file
synchronization with `fsync`. The database's WAL and root-publication protocol depends on ordered
successful synchronization boundaries. Apple's `fsync(2)` documentation explains
that a device may retain or reorder the writes after ordinary `fsync` and
recommends `F_FULLFSYNC` for database ordering requirements.

The selected SDK's `fcntl(2)` documentation and `sys/fcntl.h` describe
`F_FULLFSYNC` as performing the `fsync` operation and then requesting a device
cache flush. A separate preceding `fsync` is therefore redundant for this
per-file request. The request can be slow, unsupported, or unsuccessful on a
particular filesystem/device; successful return is not a qualified guarantee
under every power-loss scenario.

## Decision

On the admitted macOS target, the Darwin owner
(`DarwinFile::sync()`, historically named `PosixFile::sync()`) calls
`fcntl(descriptor, F_FULLFSYNC)` directly. Retry a returned `EINTR`; any other
native failure returns `ErrorCode::io` with operation context. There is no
fallback to `fsync`, `F_BARRIERFSYNC` or success. If the SDK does not declare the
required command, compilation fails rather than silently selecting a weaker
primitive. A successful call satisfies this selected native-request contract;
device honesty and physical durability remain qualification obligations.

The original decision retained non-Apple file operations. Those source paths
were later removed by [ADR 0029](0029-apple-only-product.md). The current private
compiled descriptor identifies macOS file sync as `full_fsync`; it is not part
of the persisted format or the public ABI.

Parent-directory synchronization remains a separate `fsync` request, with its
existing checked error and `EINTR` behavior. It requests persistence of directory
metadata associated with file creation. Neither the cited generic file-flush
documentation nor this change establishes a universal filesystem-independent
`F_FULLFSYNC` directory contract or power-loss qualification for newly created
directory entries. This limitation remains explicit.

This sync refinement changes no `.gsdb`/WAL bytes, commit phases, synchronization
call sites or `io`/`indeterminate` outcome classes. The selected v2 protocol is
specified separately by [ADR 0008](0008-incremental-page-wal.md). The common fault observer
retains one logical before/after pair around the whole file sync. A successful
`after` means that the selected native request completed; an interrupted or
failed native request cannot fabricate a completed logical operation.

## Verification and consequences

The accepted [local evidence](../../engineering/evidence/page-wal-v2-local-2026-11-29/README.md)
records execution from a frozen worktree at source commit
`54b5bbdc78adc8ba04bdbf7135ca17991240a1f7`. It is evidence for those committed
inputs, not an acceptance run against the mutable working tree or subsequent
documentation changes. The 26-test ASan/UBSan suite and installed consumer
passed. Native VFS tests exercised the compiled macOS descriptor and successful
real file/directory sync calls. The isolated single-translation-unit native-call
substitution test exercised successful full requests, repeated `EINTR`, terminal
errors and absence of fallback, without a production hook or mixed VFS definitions.
Its injected outcomes establish the exercised control flow, not observed kernel
signal delivery or an actual unsupported-device failure.

The v2 logical fault campaign passed 702 injected cases: 392 returned errors and
310 abrupt process cuts, including 328 sampled-prefix cases within that total.
The same frozen inputs also passed the separate five-check TSan campaign,
16 scoped static-analysis checks and 19 coverage checks. These counts do not
establish complete synchronization-path coverage or tool qualification. Internal
syscall timing, all signal schedules, unsupported external devices, directory
durability and physical power-loss qualification remain open.

Requiring the full request can increase commit latency and cause operations to
fail on filesystems that cannot support it. That failure is intentional; a caller
does not receive success for a weaker request. Existing benchmark evidence using
`fsync` must not be presented as measurement of the new request.

## Sources

- [Apple `fsync(2)` manual](https://developer.apple.com/library/archive/documentation/System/Conceptual/ManPages_iPhoneOS/man2/fsync.2.html)
- [Apple `fcntl(2)` manual](https://developer.apple.com/library/archive/documentation/System/Conceptual/ManPages_iPhoneOS/man2/fcntl.2.html)
- Selected local macOS SDK: `usr/share/man/man2/fcntl.2`,
  `usr/share/man/man2/fsync.2`, `usr/include/sys/fcntl.h`. The local manual
  distinguishes full-flush completion from barrier ordering; this decision
  selects the full request rather than the barrier alternative.
