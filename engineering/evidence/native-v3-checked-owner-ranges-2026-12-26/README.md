# Checked catalog reuse, compound absence bounds and synchronized sparse ranges

The [operational models](model.patch.gz) precede the [native change](production-and-tests.patch.gz).
The system workload contains 60 process observations at four mixed profiles.
The composite experiment contains 36 independent processes in four sizes.
Each native comparison pairs the two exact engines. The external SQL
reference runs under its existing synchronous control. These are native
observations with three matched repetitions per scale and layout. The
[host check](host-qualification.log) remains inconclusive. The script keeps
the intended deployment settings even on working machines outside the gate.

[Results and bounds](results.md) · [Native mixed samples](paired-raw.jsonl.gz) · [Compound samples](pair-raw.jsonl) · [Checksums](SHA256SUMS)

At one million rows the first reopened miss takes 46.259 → 44.975 ms.
After this proof, the next three negative lookups across distinct leading
keys take 45,069.084 → 17.167 µs, a 2,625× quotient of arm medians.
The reference takes 5.666 µs on its first miss and
10.083 µs on subsequent probes. The authority scan remains
the main unresolved latency cost. The earlier campaign reused one tuple.
Its timings cannot serve as the control for this cross-gap treatment.

Delta completed writes/s including checkpoint have a paired change of
+4.2% with two clients and +0.5% with eight on 10,000 rows.
Eight-client delta read P99 has a paired change of +11.4%.
Both layouts have a single durable writer. Catalog reuse removes redundant
preparation I/O while most wall time remains exposed to synchronization.
The population has just three matched repetitions per scale and layout.
The interval includes the workload's final checkpoint. Ratios divide within
pairs before taking the median. Absolute columns are independent medians.
The last column reports the observed paired range. Inspect all four profiles
and denominators when comparing process peaks, write completion and tails.

## Work removed and its boundary

- [Checked catalog reuse](../../../docs/spec/models/v3-private-paged-sql.md).
  The private transaction has already checked the immutable source catalog.
  With the identical still-current registered publication it lends that
  catalog synchronously to preparation. An independently owned or rebased
  publication keeps ordinary read admission. This removes one complete
  metadata traversal at that boundary. Remaining planning and durable
  barriers retain their own costs. A fault at a second table descriptor
  fails first admission and rebase, while the exact private owner counts
  zero rereads at commit. [Fault witness](../../../tests/concurrent_writer_fault_tests.cpp).
- [Reopened compound absence](../../../docs/spec/models/v3-pair-index-refinement.md).
  The declared index is (b,a). Each row has b = floor(i/64) and a = i mod 64.
  Query b at the midpoint and then at the first, third and fourth fifths,
  always with a = -1. Every two queried tuples have a live key between them.
  A completed ordered census also establishes the global inclusive bounds of
  a. The previous interval proof alone cannot cover all four positions.
  The qualified owner now checks that bound in constant space and work per
  retained proof, after the ordinary index probe and budget checks. An
  unproved miss still costs a full authoritative traversal. Neither that
  proof nor a construction proof can survive reopening on its own. The
  [negative controls](../../../tests/paged_catalog_reader_tests.cpp) include
  malformed input, endpoints, a late omitted mapping and competing work limits.
- [Borrowed locators](../../../docs/spec/models/v3-row-cursor.md).
  The checked immutable slot reader keeps compact mode and tag admission
  next to its one-based address check and performs direct payload decoding.
  A page switch clears both fields before attempting the transfer. No
  additional vector or array per leaf is retained. The control explicitly
  checks invalid large ordinals and both physical representations.
- [Physical retirement](../../../docs/spec/models/v3-unreachable-space-release.md).
  A scheduled checkpoint computes the same two-root census. It subtracts
  already synchronized absent runs in sorted order. For A census runs and
  B retained runs, the merge takes O(A + B) work plus the cost of the issued
  ranges. The per-owner retained representation fits one page. Losing a
  receipt only increases possible resubmissions. A rewrite invalidates
  intersecting evidence. Native range faults, retry, sync, reopen and explicit
  count semantics are checked by [storage cases](../../../tests/paged_storage_tests.cpp).
  Automatic maintenance remains disabled in these timed profiles. Fault
  observations provide the I/O oracle for this path. No persistent ledger,
  range grant or logical file shrink follows from a host punch.

## Reproduction on macOS

Use two detached local source trees called prior and candidate in a fresh
private scratch root. Their shared revision is `971c7964494f2728cc94c1f1c670716f806f7bb1` and is an ancestor
of [the immutable archive](https://github.com/gipidevdor/GlifiStore/tree/ba8b2b3008e06da142f4d29eda876a077d94acbc). The [commit body](prior-local-commit.txt)
also records its parent. Apply the uncompressed native patch to the candidate.
The model patch contains the corresponding obligations. The exact [preceding
native patch](preceding-archive.patch.gz) and [input object](baseline-commit.txt)
identify the preceding generation. Both native source inventories contain
206 paths, and the verification inventories contain 296 paths. Verify those
inventories before building and again after the last run.

From repository root, use the same release settings for both worktrees.
The mixed trial uses measured-build. The point probe links the independent
candidate-build archive from the identical candidate inventory. Verify the
absolute path of each worktree before running. The accepted measurement slot
requires the absence of competing compiler, test or native probe jobs.

~~~bash
bash "$evidence/native-setup.sh" "$iteration"
bash "$evidence/measure.sh" "$iteration" prepare
bash "$evidence/measure.sh" "$iteration" run
bash "$evidence/measure.sh" "$iteration" verify
~~~

Each trial has private files, matched coordinates and validated result values.
The prior arm must be clean. The paired system command proves commit and
checkpoint counts separately. The composite command verifies every reopened
hit, each of the four negative queries, value changes, delete and reconstruction.
Fresh environments can differ materially in tail behavior, power settings and
synchronization. The primary evidence remains the matched native run on one host.

## Native verification and remaining obligations

- [Release](release-integrated.log.gz) and [address and undefined behavior](asan.log.gz)
  each completed 131 tests and the installed consumer. The focused run includes
  [eight owners](focus.log.gz). [ThreadSanitizer](race.log.gz) ran 51 concurrent
  cases serially at the ordinary test timeout. No diagnostic occurred.
- [Instrumented coverage](coverage-execution.log.gz) completed 131 tests.
  [Per-program reports](coverage-by-binary.tar.gz) keep 49 scopes distinct.
  The [changed-line review](checked-coverage-review.py) admits the exact
  production diff. It identifies six executable owners and tracks the private
  header declaration plus the former implementation moved into the checked
  header. The [function inventory](checked-coverage-functions.csv) contains
  binary-local records. [Residual directions](checked-coverage-uncovered-branches.csv)
  include unvisited outcomes. These establish neither MC/DC nor an aggregate
  coverage percentage.
- Both [bounded fuzz drivers](checked-fuzz-summary.md) completed 10,636 inputs
  with zero recorded failures. Their budget cannot characterize all malformed
  inputs. The [static analysis](analysis.log.gz) includes enabled owned
  targets. The [incremental repeat](analysis-verification.log.gz) closes the
  last pinned formatting and policy prerequisites. The initial storage-test
  fixture used deduced one-element arrays where the setup takes arrays of
  images. The final pinned fixture supplies the element type explicitly.
- [Native observation validation](offline-validation.log) checks the workload
  shapes, references, output and paired statistics. [Measurement samples](measurement-monitor.log.gz)
  cover matching processes during the run, with gaps below the sampling
  interval unobservable. The [composite probe identity](pair-build-identity.json)
  records the actual included sources and archive hashes. The support scripts
  and controlled probe use the preceding chronology with the new prefix rule
  included in the retained probe source and runner identity.
- The [public owner and file model](../../../docs/spec/models/v3-unreachable-space-release.md)
  remains the storage authority. Complete media qualification, a persisted
  retirement horizon, universal absence admission, bounded writer arrival
  latency and whole-engine interference targets remain open. No release
  threshold is altered by these observations.
