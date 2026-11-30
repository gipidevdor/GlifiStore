# ADR 0007: Optimize macOS first, preserve an explicit platform boundary

- Status: historical; non-Apple admission and future-port direction superseded by ADR 0029
- Date: 2026-11-29
- Requirements: GFS-PLATFORM-001, GFS-MACOS-001, GFS-STORAGE-001, GFS-CPP-POLICY-001
- Prior model: [Platform boundary](../spec/models/platform-boundary.md)

[ADR 0029](0029-apple-only-product.md) makes the product Apple-only and removes
the experimental non-Apple backends. The decision below records the earlier
source-extraction context and its original evidence scope; its port-admission and
future-port alternatives are no longer current support policy. Native ownership,
semantic boundaries and unchanged-format obligations continue under the
[Apple-only model](../spec/models/apple-only-admission.md).

## Historical context

The current native campaigns run on macOS arm64. macOS is the first complete
functional product target. Development and profiling should concentrate on that
target, while retaining a practical path to Linux, Windows and other processors.
Operating system, instruction set and filesystem durability are different axes.
ARM64 is not an operating system; evidence from one Mac does not qualify all Macs.

The VFS previously interleaved Windows and POSIX implementations in the same
header. SQL, catalog, snapshots and persisted bytes must not become coupled to
platform APIs as optimization work grows.

## Original decision

Keep the relational engine, transaction authority and `.gsdb`/WAL codecs portable
C++23. Isolate OS detection, native headers, native resource owners and future
ISA-specific kernels under `src/platform/`. A common private VFS facade owns one
statically selected backend by value. There is no virtual filesystem hierarchy,
runtime OS selection or extra allocation for dispatch.

Initially macOS and Linux share the existing POSIX implementation. Windows keeps
its existing implementation as an experimental source path. Do not duplicate
identical POSIX loops to label them macOS optimizations. Keep current system calls,
error mapping, retry loops, exclusive ownership and synchronization order intact.
The fault observer remains around the common logical VFS operations so its model
and cut schedule continue to apply to the selected backend.

Configuration reports the **target**, not the build host, selected backend and
verification priority. Compiler target detection must agree with the configured
OS. Admit macOS, Linux and Windows explicitly; reject other targets until an
adapter and its contract are deliberately added. Other Apple OS families are not
silently treated as macOS. Linux/Windows source availability is not qualification.

The current grammar compiler and SQL auditor execute during the build. Reject
CMake configurations marked as cross-compiling until host-tool bootstrap or an
explicit target runner is specified and verified. Cross-ISA and universal macOS
builds likewise need evidence for their generator and runtime slices; target
selection alone supplies none.

macOS is the current performance and acceptance priority. Default builds do not
add `-march=native`, pin a local Apple CPU, enable fast-math, select a deployment
target from the developer's machine or tune persistent page sizes to OS pages.
Use CMake's explicit architecture/SDK/deployment settings. Future accelerated
kernels require a portable reference, feature-safe selection, equivalence tests
and retained native measurements before becoming a default. The current scoped
implementations and evidence are listed in the
[macOS optimization guide](../development/macos-optimization.md).

A bounded source-policy check over `include/` and `src/` rejects known OS/ISA
headers, target macros and native API names outside the platform directory.
It also rejects direct private
backend includes from the core. This is a maintained lexical guard, not a complete
dependency analysis or a proof that portable C++ behaves identically everywhere.

## Invariants and qualification

There remains one format and one commit/recovery protocol. Backend selection must
not change endianness, checksums, SQL results, isolation or commit-outcome classes.
No successful synchronization primitive is presented as proven physical durability.
At this decision's baseline the macOS primitive was `fsync`. The subsequent
[ADR 0009](0009-macos-full-sync.md) selects `F_FULLFSYNC` with its own prior
native-request contract and scoped evidence obligations.
Windows' existing directory-sync no-op remains explicitly unqualified.

A new port must pass the same native adapter, storage, pager, snapshot, SQL and
fault contracts where available, plus a platform-specific qualification campaign.
Cross-compilation alone is not execution evidence. ISA specialization must compare
with the reference on NULLs, overflow, tails, alignment and defined floating-point
semantics. Native atomics, resource failures, synchronization and filesystem
behavior require evidence on each selected target.

## Alternatives

Broad OS conditionals in engine components make assumptions difficult to review.
An always-virtual VFS introduces unnecessary dispatch for a fixed embedded target.
A macOS-only engine would make later portability depend on rewriting semantics.
Static adapters retain native implementation freedom with a small shared contract.

The [local campaign](../../engineering/evidence/macos-platform-local-2026-11-29/README.md)
records the extracted backend, source guard, native contract tests, unchanged fault
boundaries and retained qualification limits.
