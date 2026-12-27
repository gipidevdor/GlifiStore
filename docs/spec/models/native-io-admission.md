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
| positional write vector, owned | Admit one through 64 nonempty borrowed slices. Sum within the positive native transfer count and admit the complete range before observation. The transfer borrows only the selected logical prefix, preserves strictly positive progress and retains no addresses on return. |
| resize, owned | Check length <= `M` before native truncation. Failure gives `limit` with unchanged extent. |
| admitted transfer | Darwin requests at most `SSIZE_MAX`. Retry admitted EINTR as before. Advance completed only by a positive count at most the request. EOF gives `corruption`; zero write or an impossible transferred count gives `io`. A failure may expose or persist a transferred prefix. |
| native failure | Capture the native error before formatting or another native operation. Return its existing checked error class plus operation/numeric code. If diagnostic allocation fails, return the selected class with empty text. Do not infer rollback from the error. |
| known rejection, EOF or impossible progress | Keep the selected `invalid_argument`, `closed`, `limit`, `busy`, `conflict`, `corruption` or `io` outcome if diagnostic allocation fails. Formatting cannot change transferred bytes, source ownership or the prescribed successor. |
| successful instrumented open | Prepare observer-path ownership before native effects, then move it into place only after successful backend acquisition. Failed or repeated open preserves the old observed path. |
| instrumented write/resize/sync | Admit original state and complete request before dispatching any observer. Known invalid requests produce no events. A partial-write injection can shorten only an already admitted original span. Preserve the existing before/partial/after order for admitted requests. |
| parent-directory sync | Reject empty/NUL paths before deriving/opening the parent. Preserve the existing directory sync/retry/close effects and captured error. |
| destruction | Exactly one owner makes the existing best-effort close; no extra close or new close-error guarantee. |

**NIO-1:** no admitted offset conversion loses value, and the completion counter
cannot exceed the original size. Bounds precede memory access and native effects.
Contiguous reads and writes share the same admission and progress loop. The
compile-time operation selects the syscall, the buffer's access mode and the
failure mapping. At each iteration borrow only the untransferred suffix, with
`completed + requested` bounded by the admitted extent. An interrupted call
reuses the same suffix. A positive short result advances to the first
untransferred byte. The loop retains constant space, performs one syscall per
attempt and does no work proportional to the bytes other than the transfers.
For an admitted offset `o`, extent `n` and cut `p <= n`, the interval
`[o,o+n)` partitions into `[o,o+p)` and `[o+p,o+n)`. The shared range
predicate `n <= M-o` implies both subranges are admitted, and admitting the
first subrange establishes that `o+p` can be formed before testing the
second. Their conjunction implies the original predicate by adding
`p` to `n-p <= M-(o+p)`. The transfer loop maintains this partition at
the completed prefix length. Advance it by a checked positive count.
An interrupted attempt preserves it. A terminal failure retains only the
completed-prefix guarantee and leaves publication to the caller's protocol.
**NIO-2:** repeated open does not orphan the original resource or its exclusive
lock. Destruction releases that original resource exactly once.
**NIO-3:** diagnostic construction uses bounded operation labels and stack
numeric formatting. The owning diagnostic allocates only on failure. Exhaustion
at this point keeps the selected checked error and discards any partial text.
One bounded label and one machine-width number give constant formatting work
and storage independently of the requested bytes and slices.
Path and observer preparation have separate allocation contracts before native
effects. The fault observer path copy preserves its `limit` result when
diagnostic text cannot allocate. A stale success errno is never interpreted as failure.
The vector adapter uses a bounded array of native descriptors. A positive
short result advances the first descriptor and its partial base pointer
without re-listing the earlier slices. The availability fallback keeps the
same byte stream and error mapping using ordinary positional slices. The
fault observer sees the admitted logical vector as one write and can shorten
its prefix through any descriptor.
An explicitly enabled test-only exact-read observer sees only admitted
read ranges, with before and complete-transfer events. Its default-disabled
mode preserves existing mutation event counts. A returned read failure
neither gives content-validation authority nor permits replay or repair.
No observer code enters the ordinary native build.
**NIO-4:** existing admitted transfer and file-sync requests keep their order,
including macOS full sync without a weaker fallback. No persistence bytes change.
**NIO-5:** no existing descriptor becomes an owner until its type has been
confirmed. Existing-path admission adds one type inspection and at most one
status update, with constant storage and no data transfer or allocation
proportional to the file. The temporary flag guards acquisition of objects
like FIFOs without promising bounded kernel service time in all filesystems.
An accepted regular descriptor uses ordinary blocking positional I/O.

## V3 anchor reads

The open path holds the exclusive main-file lock and admits the physical
extent before reading the two fixed-width anchors in order. It reads
each slot into the same private page buffer and decodes it after the
exact transfer completes. An I/O failure returns before selecting a
root. A malformed anchor leaves its slot unavailable to recovery.
The [V3 file model](v3-file-foundation.md) defines when the decoded
anchors agree with the WAL and when a surviving anchor permits recovery.
For slot width `S`, the path uses one `S`-byte buffer and reads `2S`
bytes in two requests absent partial progress.

## Verification obligations

Use valid tiny buffers and extreme offsets; never construct invalid huge spans or
create huge files to test admission. Check `UINT64_MAX`, `M+1`, an empty transfer at
`M`, rejected nonempty transfer at `M`, rejected overlarge resize, unchanged file
size/data and untouched destination canaries. Check unopened operation classes.
The [foundation witness](../../../tests/foundation_tests.cpp) also checks
the two-part admission law and rejection class over a finite offset domain,
using the ordinary range guard with a narrow signed offset type and no I/O.
Check repeated open to a different path leaves the original data/lock reachable
and does not create the other file. Check embedded-NUL paths do not create their
OS-visible prefix. Native-specific transfer splitting and errors require focused
native/synthetic evidence on the admitted Mac target.
Exercise both existing acquisition modes with a FIFO in a disposable private
directory, confirm the owner remains closed, and open a regular file using the
same owner after rejection. Check checked absence, final-component symlink
policy and regular byte transfer separately.
Test diagnostic allocation failure after a simulated terminal full sync error
and at rejected admission and EOF. Check the returned categories, exact native
call sequence and the usability of the existing owner after failure.
Compare the two contiguous operations on interrupted, short and terminal
outcomes. Verify exact positions and widths after short progress, data and
destination preservation on zero progress, and the established read and write
distinctions for EOF, impossible counts and native errors.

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

## Explicit unreachable range release [I]

The [V3 maintenance owner](v3-unreachable-space-release.md) separately admits
absent in-extent page intervals. The native descriptor rechecks descriptor
ownership, nonempty transfer and representable exclusive end before any fault
observer or `F_PUNCHHOLE` operation. The Darwin backend borrows a zero-initialized
native request for one exact extent and retries only an interrupted syscall.
Unsupported sparse operations produce `unsupported`. Terminal errors preserve
`io`. Neither physical success nor a partially effective failure supplies
allocator authority or changes file length. There is no write-prefix injection
for this native operation. Successful maintenance acknowledges a nonempty set
only after the ordinary full file sync.
