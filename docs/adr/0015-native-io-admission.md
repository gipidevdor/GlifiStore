# ADR 0015: Check native file state, paths and representable I/O ranges

- Status: accepted; implemented with bounded local macOS verification
- Date: 2026-11-29
- Requirements: GFS-PLATFORM-001, GFS-STORAGE-001, GFS-CPP-POLICY-001
- Prior model: [Native I/O admission](../spec/models/native-io-admission.md)
- Refines: [Platform boundary](0029-apple-only-product.md)

## Decision

Keep file representation and commit order under the storage authority.
The private native boundary checks its transfer and synchronization contract.

- Reject `open` on an already owned object with `invalid_argument`, preserving its
  original handle, lock and observer path. Reject empty or embedded-NUL native
  paths before an OS call, including the separate parent-directory request.
- Reject lock/size/read/write/resize/sync on an unopened owner with `closed`.
- Admit a transfer only if its offset and complete half-open extent fit the
  nonnegative native signed-offset domain. Reject an excess as `limit` before
  reading/writing a buffer or changing bytes. An empty span at the maximum offset
  is valid; a one-byte span there is rejected because its endpoint exceeds the
  representable file extent. Admit resize only up to that same maximum.
- Bound each Darwin transfer to `ssize_t`'s positive maximum.
  Preserve EINTR retry, incomplete-read and zero-write
  outcomes. Reject an impossible native transferred count exceeding the request
  instead of overflowing the completion counter.
- Capture `errno` immediately following a failed native call.
  Format the numeric native code with stack storage and append it to the operation;
  do not consult a shared `strerror` buffer or build intermediate numeric strings.
  The current owning `Error::message` is still `std::string` and can allocate.
  Allocation-free error construction requires a separately implemented bounded
  diagnostic representation; this decision does not claim that work complete.

The common VFS still owns one backend by value and wraps the same logical fault
boundaries. The instrumented facade performs state/path admission before copying
an observer path. Only its successful `open` adopts the prepared observer path in the
instrumented variant. There is no new public database option or serialized field.
Instrumented write/resize/sync also admit the original state/range before
observer dispatch or partial-span injection. Admitted existing database
operations retain their observer and synchronization order.
[V3 anchor reads](../spec/models/native-io-admission.md#v3-anchor-reads)
use the admitted main-file owner.

## Existing Darwin descriptor admission

The private Darwin boundary admits regular file descriptors. Exclusive
creation already supplies that kind. An existing-path open requests
nonblocking acquisition without terminal attachment, verifies the returned
descriptor's type and restores blocking status before publishing the owner.
The checked-open and open-or-create entry points keep their respective
final-component symlink policies. An unopened owner closes a rejected
candidate before returning a diagnostic and may accept a later valid open.

This decision refines native argument and owner admission. Admitted regular
files keep their representation and the same page, snapshot and WAL
operations following acquisition, including lock, transfer and synchronization
order. It adds a fixed amount of cold-open native work and leaves persistence
selection and commit and recovery readiness to the corresponding storage model.

## Consequences and limits

This turns previously unsupported private misuse into checked rejection. It does
not prove the validity of an arbitrary caller-provided pointer or live span,
prevent external handle closure or path replacement, reject symlinks generally,
or establish main/WAL identity. Those remain separate contracts.

Native maximum offsets are representability limits rather than supported database
capacity. The storage layer continues to enforce its much smaller format bounds.
Full sync and physical durability retain their separate contracts.

[Local verification](../../engineering/evidence/native-io-admission-2026-11-29/README.md)
records standalone ordinary/instrumented boundary tests and unchanged synthetic
macOS sync control flow. Integrated recovery and additional Apple target
admission are separate obligations.
