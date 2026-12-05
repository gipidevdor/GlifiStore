# Native file admission and error capture

- Status: prior contract implemented; bounded local verification recorded
- Requirements: GFS-PLATFORM-001, GFS-STORAGE-001, GFS-CPP-POLICY-001
- Decision: [ADR 0015](../../adr/0015-native-io-admission.md)
- Composition: [Native VFS](storage-foundation.md#native-file-and-vfs),
  [macOS sync](macos-sync.md), [platform selection](platform-boundary.md)

Use `M=(Q,D,Sigma,->,Q0,Inv,Out)` from the
[operational-model discipline](../operational-model-v1.md).
`Q={unopened,checking_existing,owned,operating,destroyed}`, `Q0={unopened}`.
`D` contains the native handle or an unpublished acquisition candidate, path,
requested range, remaining/completed counts, captured native error and optional
test observer path. Modes are the single Darwin backend,
ordinary/fault instrumentation and transfer/resize/sync operation.

Let `M` be the lesser of `UINT64_MAX` and the maximum positive native signed
offset (`off_t`). A transfer admits `offset <= M` and
`size <= M-offset`. This subtraction-based guard avoids overflow in both the
half-open endpoint and later `offset+completed` operations. It admits zero bytes
at `M` and rejects positive bytes there. A span still requires live valid storage;
this guard is not validation of arbitrary native addresses.

| Event / source | Guard, effect and successor |
| --- | --- |
| `open(path)`, owned | Return `invalid_argument`; do not copy/adopt another native handle, change its lock or replace the observed path. |
| `open(path)`, unopened | Reject empty or embedded-NUL native paths as `invalid_argument`. Successful exclusive creation admits a regular file and returns `true`. Only `EEXIST` enters existing acquisition, which follows the final symlink as before and returns `false` on successful adoption. |
| `open_existing(path)`, unopened | Apply the same lexical guard, decline a last-component symlink and never create. `ENOENT` gives `false` and retains `unopened`. An accepted descriptor gives `true`. |
| existing acquisition | Request nonblocking acquisition and decline terminal attachment. Check the actual candidate descriptor with `fstat`. If it names a regular file, clear the acquisition-only nonblocking status before adoption. An unsupported descriptor kind gives `invalid_argument`. A native open, inspection or flag error gives `io` with its captured operation and errno. Close a rejected descriptor before constructing the diagnostic and retain `unopened`. |
| lock/size/read/write/resize/sync, unopened | Return `closed` before any native operation. This state check precedes range admission. |
| read/write, owned | Check the complete representable range before buffer access or OS calls. Failure gives `limit` with unchanged bytes/extent. Empty admitted spans return success without native transfer. |
| resize, owned | Check length <= `M` before native truncation. Failure gives `limit` with unchanged extent. |
| admitted transfer | Darwin requests at most `SSIZE_MAX`. Retry admitted EINTR as before. Advance completed only by a positive count at most the request. EOF gives `corruption`; zero write or an impossible transferred count gives `io`. A failure may expose or persist a transferred prefix. |
| native failure | Capture the native error before formatting or another native operation. Return its existing checked error class plus operation/numeric code. Do not infer rollback from the error. |
| successful instrumented open | Prepare observer-path ownership before native effects, then move it into place only after successful backend acquisition. Failed or repeated open preserves the old observed path. |
| instrumented write/resize/sync | Admit original state and complete request before dispatching any observer. Known invalid requests produce no events. A partial-write injection can shorten only an already admitted original span. Preserve the existing before/partial/after order for admitted requests. |
| parent-directory sync | Reject empty/NUL paths before deriving/opening the parent. Preserve the existing directory sync/retry/close effects and captured error. |
| destruction | Exactly one owner makes the existing best-effort close; no extra close or new close-error guarantee. |

**NIO-1:** no admitted offset conversion loses value, and the completion counter
cannot exceed the original size. Bounds precede memory access and native effects.
**NIO-2:** repeated open does not orphan the original resource or its exclusive
lock. Destruction releases that original resource exactly once.
**NIO-3:** diagnostic construction uses the captured code and stack numeric
formatting. The existing owning `std::string` diagnostic can still allocate and
raise an uncovered resource exception; this is separate from the checked normal
return outcomes. A stale success errno is never interpreted as failure.
**NIO-4:** existing admitted transfer and file-sync requests keep their order,
including macOS full sync without a weaker fallback. No persistence bytes change.
**NIO-5:** no existing descriptor becomes an owner until its type has been
confirmed. Existing-path admission adds one type inspection and at most one
status update, with constant storage and no data transfer or allocation
proportional to the file. The temporary flag guards acquisition of objects
like FIFOs without promising bounded kernel service time in all filesystems.
An accepted regular descriptor uses ordinary blocking positional I/O.

## Verification obligations

Use valid tiny buffers and extreme offsets; never construct invalid huge spans or
create huge files to test admission. Check `UINT64_MAX`, `M+1`, an empty transfer at
`M`, rejected nonempty transfer at `M`, rejected overlarge resize, unchanged file
size/data and untouched destination canaries. Check unopened operation classes.
Check repeated open to a different path leaves the original data/lock reachable
and does not create the other file. Check embedded-NUL paths do not create their
OS-visible prefix. Native-specific transfer splitting and errors require focused
native/synthetic evidence on the admitted Mac target.
Exercise both existing acquisition modes with a FIFO in a disposable private
directory, confirm the owner remains closed, and open a regular file using the
same owner after rejection. Check checked absence, final-component symlink
policy and regular byte transfer separately.

Review notes preceding implementation: state/path guards must run before the
instrumented observer-path copy; parent-directory failures capture errno before
close; reported file sizes reject negative values before unsigned conversion.
Final code review further requires instrumented write/resize/sync to preflight
the original request before observer dispatch or prefix injection; ordinary
backend admission remains authoritative and independently enforced.

The integrated storage/fault matrix must retain its admitted old/new outcomes and
wire compatibility. Native pointer misuse, external handle/path replacement,
arbitrary device behavior, complete syscall/OOM schedules and physical power loss
remain outside this finite campaign.

The [local evidence](../../../engineering/evidence/native-io-admission-2026-11-29/README.md)
records separate ordinary/instrumented sanitizer runs and synthetic macOS sync
checks. It does not discharge the full integrated storage/fault obligation.
