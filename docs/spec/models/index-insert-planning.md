# B+Tree insertion planning

- Status [I] implemented following prior model review
- Requirement GFS-INDEX-PAGES-001, [Storage phase](../../roadmap.md)
- Composition [Slotted leaf payload](index-leaf-page.md), [branch and point lookup](index-branch-page.md), [Foundation pager](../pager-foundation.md)
- Sources [Planner](../../../src/storage/index/tree_insert.cpp), [native test](../../../tests/index_insert_tests.cpp)

One plan prepares insertion of a unique encoded key and its nonzero record
identifier into an existing tree. The caller supplies a root identifier, its
exact height in pages, a live buffer pool and a bounded ordered list of page
identifiers reserved exclusively for this operation. The input tree has one
admitted page geometry throughout. The original tree remains visible under
its old root. The planner returns an owned sequence of replacement page
images and a root identifier and height for point lookup after installation.
The Foundation pager can host images in bounded tests. SQL catalog
publication and the v2 WAL retain their existing authority.

## Ownership, initial states and modes

The caller retains the pool and key bytes for the duration of the call and
serializes mutable access to the pool and referenced pages under the existing
pager contract. The source tree is stable while the planner runs. Its
descendants use unique child ownership within that root, live child identifiers
and separator fences that cover all descendant keys. All reservations are
disjoint from every live tree and other writer. The planner checks distinct
nonzero reservation identifiers and rejects a reservation naming the root or
any immediate child or nonzero leaf successor it encounters. Validation is
limited to the visited path. Proving those reservations cannot name unvisited
pages remains the caller's responsibility.

The admitted geometries are 4, 8, 16 and 32 KiB. A root leaf represents height
one. The planner accepts heights from one through 16 and up to 33 reserved
identifiers. Each phase owns private scalar planning state. Descent retains
only source identifiers while ascending retains candidate images and one
promoted separator. The planner borrows one page pin at a time. Candidate
image bytes do not borrow from the caller or from pinned frames. Remaining
reservations belong to the caller after any outcome.

## States and guarded transitions

| State and event | Guard and transition |
| --- | --- |
| `Unadmitted`, start | Validate the nonzero root, height, reservation list and nonempty key with nonzero record identifier. Apply the geometry-dependent key extent as soon as the root is read. Invalid values give `invalid_argument` or `limit`. |
| `Descending`, read branch | Borrow one pin and open a checked branch image. Reject cycles, reservation overlap with checked child identifiers and invalid child access. Choose the child using the branch's lower fences. Remember the path identifier and release the pin before descending. |
| `Descending`, read leaf | Open a checked leaf. Reject a reservation naming the observed successor and reject an equal key with `constraint`. Copy private bytes, acquire the next reserved identifier and insert. If the leaf is full, acquire a second identifier and use the leaf split to form two linked images. Record the first key of the right image as the separator to promote. |
| `Ascending`, read original parent | Reacquire its pin and open its checked branch. Replace the unique reference to the old child with the left replacement, preserving that child's lower fence and all unrelated edges. For a split child, insert its new separator and right replacement immediately after the left edge. Build one image with the next reserved identifier. If full, acquire a second identifier, split the submitted branch and carry its promoted separator. |
| `Ascending`, finish old root | A single rebuilt image supplies the result root at the original height. If two images result, build a one-separator root from the next reservation and increase height by one. A growth beyond 16 returns `limit`. |
| `Planning`, rejection | Missing reservations and allocation failures give `limit`. Report invalid source payloads, repeated path identifiers and contradictory selected child edges as `corruption`. Preserve a root pin argument error and existing busy/I/O/pool health outcomes. A malformed descendant pin argument gives `corruption`. Release the pin and discard partial images before returning an error. |
| `Prepared`, return or discard | Transfer an owning result in child-before-parent order or discard it. Publication and reclamation remain caller operations and have no transition within this model. |

## Invariants and refinement

- Each source pin is read-only. The planner never allocates, installs, deallocates
  or publishes a logical page in the pager. A pool cache miss can write back a
  previously dirty frame under the existing cache contract. Health and
  physical I/O retain that contract.
- Output consumes a prefix of the reservation sequence. Every image has the
  source geometry. There are at most two images per source level plus one new
  root. Rebuilding a parent replaces exactly the chosen child. Splitting
  preserves its key and child order across the two replacements and the
  promotion. Child references to completed images precede their parents in the
  returned sequence.
- Root-based point lookup in the prepared version sees all earlier entries
  and the insertion. Root-based point lookup in the original version sees
  the original entries. The leaf split connects its replacement pair and
  carries the old successor. A predecessor outside the copied path can still
  name an earlier leaf version. Range scans and recycling those linked pages
  require a separate version-aware traversal and retirement contract.
- Planning acquires at most one pin at a time and reads at most twice the input
  height minus one pages. Output is bounded by 33 images of at most 32 KiB.
  Temporary branch descriptors reference one checked pinned source and one
  bounded copy of the promoted key. Existing split codecs bound their scratch.
  Widths and indices follow checked page geometry and reservation bounds.
- Planning has no automatic retry, lock-free, fairness or wall-clock
  guarantee. The caller can retry against a stable source with additional
  reservations or after resolving a pager error. Supported allocation failures
  become `limit` once private ownership unwinds. Constructing an error
  diagnostic can itself allocate.

The C++23 tests use an ordered point oracle, an exact copy of the
original source pages, a full path forcing propagation through two internal
levels and root growth, a promotion contained by a fitting parent, an
independent reopen of installed pages, and
negative cases for duplicates, insufficient reservations, invalid identifiers,
malformed paths and buffer exhaustion. These witnesses leave SQL maintenance,
durable root publication, version-aware scans, structural deletion, retirement,
WAL recovery of page-tree changes and physical power-loss qualification open.
