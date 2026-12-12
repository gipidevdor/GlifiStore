# ADR 0029: Make GlifiStore an Apple-only C++23 product

- Status: accepted product direction; macOS is the admitted native target.
- Date: 2026-11-30.
- Authority: maintainer direction to abandon non-Apple ports and prioritize Apple performance.
- Requirements: GFS-PLATFORM-001, GFS-MACOS-001, GFS-OPT-001, GFS-CPP-POLICY-001.
- Prior model: [Apple-only admission](../spec/models/apple-only-admission.md).
- Supersedes the [earlier platform policy](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0007-macos-first-platform-boundary.md).

## Decision and reviewed boundaries

Keep the SQL engine, catalog, transactions and codecs in C++23. Use Darwin-native
resource ownership behind the private platform boundary. Remove the experimental
non-Apple file implementation and reject non-Apple configurations and compiler
targets before producing an engine. The currently admitted Apple OS is native
macOS. Apple mobile, simulator, Catalyst and cross-build delivery need explicit
host-tool, SDK, lifecycle and storage contracts before admission; product direction
alone does not make them supported.

This direction changes support and build admission, not wire bytes, SQL semantics,
transaction outcomes, WAL ownership, recovery or synchronization order. Retain
checked little-endian codecs, one catalog and one commit authority. Retain required
full file synchronization and directory synchronization; platform exclusivity does
not establish physical power-loss qualification. Intel and Apple silicon are
separate performance populations; no local CPU, VM page size, fast-math or native
ISA flag becomes an implicit deployment assumption.

## Performance acceptance

Optimize latency and throughput on explicitly declared Apple workloads while
preserving exact results, isolation and recovery. Report memory and setup costs
alongside operation latency, and distinguish cold/first use from reusable state.
A winning kernel or scheduling primitive is not a universal database result.

Prioritize measured write preparation, commit work and I/O, snapshot-safe parallel
execution, bounded caches and typed native kernels. Keep framework packaging as a
separate integration concern. Evaluate Dispatch with the same work and completion
contract before selecting it; scheduling overhead can outweigh small tasks.
Do not enable cache bypass, weaker sync, asynchronous durability, GPU placement
or a new allocator merely because a native API exists.

Apple's [Dispatch loop guidance](https://developer.apple.com/documentation/dispatch/dispatch_apply)
and [concurrency guidance](https://developer.apple.com/library/archive/documentation/General/Conceptual/ConcurrencyProgrammingGuide/OperationQueues/OperationQueues.html)
support measuring independent batched work and scheduling overhead.

## Verification and remaining work

Verify explicit rejection of non-Apple target configurations and mismatched SDKs,
macOS adapter ownership and I/O contracts, synchronization fault behavior, native
instrumented tests and installed-package use. Retain prior campaigns as historical
evidence under their original scope. Native measurements qualify only the tested
hardware, build and workloads. All product, durability and assurance gates remain
open until their stated evidence supports closure.
