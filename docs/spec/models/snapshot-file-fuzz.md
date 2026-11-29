# Snapshot-file corruption fuzz model

- Status: **[I] implemented and locally exercised**, revision 3. The initial
  model and canonical seed amendment were reviewed before implementation;
  this revision reports the subsequent campaign without changing its source.
- Authority: [operational models](../operational-model-v1.md),
  [snapshot fault model](../snapshot-fault-model-v1.md), the versioned
  [container v2](../storage-v2.md) and
  [ADR 0008](../../adr/0008-incremental-page-wal.md).
- Source: [snapshot-file harness](../../../fuzzing/snapshot_file.cpp); isolated instrumented engine
  variant, libFuzzer, ASan and UBSan. The ordinary engine must not be linked into
  the same process as the instrumented variant.
- Requirement: exercise complete `.gsdb`/WAL opening, validation and recovery on
  bounded corrupted file pairs. This is separate from the catalog decoder and
  from the interruption matrix's old-or-new state oracle.

## State, ownership and modes

Instantiate `M=(Q,D,Σ,→,Q0,Inv,Out)` as follows. One serial libFuzzer process owns
one atomically created unique scratch directory, one reusable main/WAL pair,
immutable in-memory seed pairs and the current bounded input. No user directory
is recursively removed: only the successfully created owned child is cleaned.
Native handles are closed before rewriting either file. Fuzzer workers are
separate processes; concurrent calls into one harness instance are unsupported.

States are `Uninitialized`, `Seeding`, `Ready`, `Mutating`, `Opening`,
`Accepted`, `Verifying`, `Rejected`, `Failed` and `Destroyed`. `Ready` means
all seed files have been captured into owned memory and no file handle or fault
observer is live. `Accepted` means a private `SnapshotFile` owner was returned;
it says nothing about whether opening modified either file. `Rejected` means
opening returned a checked error; external bytes may already have changed.

Input modes are `healthy-seed`, `committed-successor-seed` and `raw-pair`.
Healthy state has one deterministic 16 KiB payload and an empty WAL. The second
seed starts from that checkpoint, mutates a few payload bytes, then returns an
injected I/O failure immediately before the first main-file write. Its WAL
therefore contains the committed successor while the main file is unchanged.
The observer exists only while constructing this seed; no input asks the harness
to terminate a process or inject faults during opening or verification.

Seed construction replaces the runtime-generated identity with one fixed nonzero
128-bit private fixture token in both superblocks and in the committed WAL header.
It recalculates the root checksums, WAL header checksum and its footer binding and
checksum according to [container v2](../storage-v2.md). Frame/payload bytes and
their checksums are unchanged. Both canonical seed pairs must independently open
to their exact intended generation and payload before becoming input templates.
The scratch path remains unique but is not encoded in either image. Thus the
same bounded input produces the same initial file bytes in another process.
This is fixture setup only; production identities and persistence are unchanged.

An input of at most 4096 bytes selects a seed, supplies file-select/16-bit-offset/
byte-value patch records, and can truncate either or both selected images. The
raw mode splits its bounded bytes into arbitrary main/WAL images. Optional
superblock checksum repair uses the versioned root layout. This per-input repair
must not repair payload or WAL checksums or invent a successful-state oracle;
it is distinct from the complete one-time canonical fixture binding above.

## Guarded transitions

| From | Event / guard | Action and external effect | Outcome / successor |
| --- | --- | --- | --- |
| `Uninitialized` | First input | Atomically create owned scratch; begin seed setup. | `Seeding`, or environmental setup failure → `Failed`. |
| `Seeding` | Healthy seed setup | Open, commit one page, close and capture main/WAL bytes. | Checked success → continue; any setup error → `Failed`. |
| `Seeding` | Committed successor setup | Attach scoped observer; fail before first main write after WAL sync; require `indeterminate`; detach observer, close and capture bytes. | Require observer hit and nonempty WAL → continue; otherwise `Failed`. |
| `Seeding` | Canonicalize fixtures | Replace only the seed identity and dependent metadata checksums; independently write/open/read both pairs without an observer. | Require complete intended snapshots → `Ready`; otherwise `Failed`. |
| `Ready` | Input larger than 4096 bytes | Ignore it without disk I/O. | `Ready`. |
| `Ready` | Bounded input | Copy selected seed or split raw bytes; apply only checked in-range patches and bounded truncation. | `Mutating`. |
| `Mutating` | No owner/observer live | Replace only the owned main/WAL pair with mutated images. | `Opening`, or harness I/O failure → `Failed`. |
| `Opening` | `SnapshotFile::open` returns error | Accept the checked rejection without assuming unchanged bytes or comparing diagnostic text. | `Rejected` → `Ready`. |
| `Opening` | Open returns owner | Read its complete owning snapshot, close the owner. | `Accepted` → `Verifying`; a failed read after successful open violates the harness invariant. |
| `Verifying` | Reopen same resulting pair without mutation | Require open/read success, identical generation and every payload byte, and an empty retired WAL; close. | `Ready`; disagreement or unexpected error → `Failed`. |
| Any stable state | Normal process destruction | Close owners and remove only the owned scratch child, best effort. | `Destroyed`. |

Production `Result` allocation errors remain checked operation failures. Harness
setup/allocation/I/O failures and invariant violations intentionally escape as
exceptions so libFuzzer retains a crashing input; campaign triage must distinguish
environmental exhaustion from a database defect. No catch-all may hide an
unexpected exception from production code.

## Invariants and refinement obligations

| ID | Predicate and boundary | Establishment / preservation obligation |
| --- | --- | --- |
| SF-FUZZ-01 | Mutated input images are derived only from owned bounded seeds or at most 4096 raw bytes. | Checked patch indexes, capped input and truncation lengths; no path is taken from input. |
| SF-FUZZ-02 | No fault observer is attached during any input open/read/reopen. | Seed observer scope ends before returning `Ready`; all callbacks are `noexcept` and never terminate a process. |
| SF-FUZZ-03 | At every disk rewrite, all native file owners from the preceding iteration have been destroyed. | Lexical ownership around both opens; one pair reused serially. |
| SF-FUZZ-04 | Accepted recovery is byte-for-byte stable after clean reopen and has retired its WAL. | Compare complete owned payload vectors and generation; a checksum-only comparison is insufficient. |
| SF-FUZZ-05 | Rejection does not assert rollback or byte stability. | Never compare rejected file images to the input or seed. |
| SF-FUZZ-06 | Scratch images remain below 256 KiB in the admitted seeded corpus. | One-page old state and at most one-page redo seed; final extent checks expose a violated storage bound. Arbitrary corrupt bytes are not trusted lengths. |
| SF-FUZZ-07 | Immutable canonical seeds are byte-for-byte repeatable across processes with the same source version. | Fix only fixture identity and dependent checksums, then require exact healthy/successor snapshots. No clock/path/random bytes remain in a seed. |

This harness maps concrete `open`, `read`, owner destruction and second `open`
to the transition table. It does not prove this refinement, checksum collision
freedom, old-or-new recovery for arbitrary corruption, or physical durability.
Arbitrary byte corruption can legitimately be rejected. A successful corrupted
input can also describe a different valid database; it need not equal either
original seed.

## Progress, bounds and verification

The target is opt-in and uses native synchronous I/O. Seed creation runs once per
process; each input uses one pair and at most two opens. There is no harness retry
loop after a database error. Allocation and native I/O may block or fail; the
4096-byte input cap does not bound production validation work independently of
the persisted format's checked limits. Fuzzer RSS, run count and wall time must
also be configured by the runner. Normal scope/static destruction cleans scratch;
sanitizer aborts, signals and machine loss may require the campaign's external
cleanup after crash artifacts are retained.

The [retained local campaign](../../../engineering/evidence/page-wal-v2-local-2026-11-29/README.md)
reports 2,437 snapshot-file inputs in 21 seconds with ASan and UBSan, using a
configured budget of 10,000 runs or 20 seconds. The actual run count is not
10,000; native recovery I/O consumes part of this bounded campaign. The runner
sets mutation seed `475344`, maximum input length 4096 and RSS limit 512 MiB.
Canonical initial pair bytes are repeatable for a given input and source;
the time-limited campaign's run count and timing are not deterministic guarantees.
This is a bounded smoke campaign, not coverage completion or exhaustive fuzzing.
No performance or physical power-loss qualification follows from it.

The tested immutable source commit is
`54b5bbdc78adc8ba04bdbf7135ca17991240a1f7`; its harness Git blob is
`9ec207215776fdae6e8c3fdc65930986facc1761`. This revision is a post-campaign
report and was not part of that frozen input tree. Source reconstruction,
toolchain, command logs and corpus provenance belong to the retained campaign
record; the source commit identifier alone is not an independent source archive.

| Case | Required observation | Evidence / remaining gap |
| --- | --- | --- |
| Unpatched healthy and committed-successor seeds | Successful open, full-payload stability, retired WAL | Both canonical seeds are checked during setup in the retained campaign; not a general crash theorem. |
| Header/payload/frame/footer patches and truncated images | Checked rejection or stable accepted result | 2,437-input sanitizer campaign passed; no claim that every mutation combination was exercised. |
| Raw short/invalid pairs | Checked rejection without memory-safety failure | Mode available in the retained bounded campaign; valid large raw files and exhaustive mode/path coverage are outside the evidence. |
| Environment failure | Distinguishable harness failure rather than swallowed exception | Campaign triage; no complete allocation/I/O exhaustion injection. |

Implementation, prior model review and campaign result remain separate records.
The campaign supports only its observed cases; neither this model nor the passing
run supplies a formal correctness proof.
