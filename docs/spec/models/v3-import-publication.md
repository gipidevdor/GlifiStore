# Atomic publication of a verified import stage [I]

This component implements only the namespace transition in the
[v3 compatibility and cutover contract](../storage-v3.md#compatibility-and-cutover).
The caller owns a reserved private staging subdirectory of the destination directory,
has independently compared all typed contents against a retained v2 source
admission, and supplies the exact verified v3 anchor. The caller retains the
source owner throughout publication. It closes the staging writer before this
call and keeps the verified image immutable until the new owner has taken its
locks. A caller that changes the stage or uses an unreserved namespace has not
met the publication preconditions.

## State and modes

An admitted stage owns a regular v3 main independently verified for typed
contents, and an absent or empty sidecar. The owner may attempt publication
against an unused destination. The resolved stage directory is a private
child of the resolved destination directory. Distinct directories keep stage
main and sidecar names disjoint from the installed names under filesystem
case and normalization rules. Only the caller owns stage cleanup.

| State | Guard and transition |
| --- | --- |
| Reserved | Require a private staging subdirectory of the destination parent with only owner permissions. Check for any existing destination main or WAL entry, including symlinks. Reject existing entries without opening them. |
| Admitting | Require single-link regular stage main and optional sidecar. Open and exclusively lock main, then lock an existing WAL. Require the exact expected main extent and two valid equal v3 anchors matching the verified anchor. Require the staged sidecar to be absent or empty. |
| Synchronizing stage | Synchronize the staged main under its native lock. Any checked failure before installation leaves the destination unmodified. |
| Installing | Install the staged inode under the final main name using the existing no-replace operation. An existing name returns `conflict`. Retain the staged lock. The destination sidecar remains absent. |
| Installed | Synchronize the destination parent. Return success after the parent sync. An I/O or resource error from this point returns `indeterminate` and requires inspecting the destination before retry. The destination is never unlinked by the publisher. |

## Invariants and refinement

- The caller controls both namespaces against uncoordinated replacement,
  foreign links, writes and WAL creation. A competing admitted database open
  encounters the staged inode lock during installation. A competing create
  cannot replace an existing main. A native link operation never modifies the
  staged main's bytes or overwrites the destination.
- The exact extent and anchors bind the call to the prepared v3 file owner
  and generation. These checks complement the caller's independent typed
  comparison. They do not substitute for checking reachable catalog pages and
  records. Source bytes and locks belong to the separate source admission.
- The publisher's storage use is two native handles and one fixed-size anchor
  image. It creates no database pages and writes no WAL. After success or a
  post-install indeterminate result, removing the private stage links cannot
  replace or remove the installed destination links. Cleanup must be limited
  to the caller's staged main and WAL names.

### Allocation failure reporting [I]

Before the installation guard is set, a standard allocation failure returns
`limit` and an exception from filesystem inspection returns `io`. After
installation, either returns `indeterminate` and leaves the installed inode
linked. If formatting an exception diagnostic runs out of memory, retain the
selected error code and return an empty message. The error return requires no
additional allocation, file operation, or cleanup beyond closing the publisher's
native handles. Native witnesses must check the returned code and the retained
or absent destination against the installation guard.

## Traceability and witnesses

This component refines `GFS-FINAL-PAGED-HTAP-001`. The implementation is in
[`import_publish.cpp`](../../../src/storage/paged/import_publish.cpp).
The [native witnesses](../../../tests/offline_import_tests.cpp) exercise an actual
staged v3 image, target main and WAL conflicts, rejection of overlapping
stage and destination directories and rejection of a dirty or aliased stage,
a pre-install sync failure and an indeterminate parent sync after
installation. Both successful and indeterminate installations open as the
exact prepared v3 file after the staging links are removed.
