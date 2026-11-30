# Platform boundary and macOS optimization policy

- Status: prior contract implemented and locally exercised on the recorded macOS arm64 target
- Requirements: GFS-PLATFORM-001, GFS-MACOS-001, GFS-STORAGE-001, GFS-CPP-POLICY-001
- Decision: [ADR 0007](../../adr/0007-macos-first-platform-boundary.md)
- Composition: [Native VFS model](storage-foundation.md#native-file-and-vfs),
  [fault model](../snapshot-fault-model-v1.md),
  [source tooling](frontend-tooling.md)

Use `M=(Q,D,Sigma,->,Q0,Inv,Out)` from the
[operational-model contract](../operational-model-v1.md). This is an a priori
refinement contract; implementation and evidence must precede any stronger claim.
The [local campaign](../../../engineering/evidence/macos-platform-local-2026-11-29/README.md)
retains the implementation inputs and bounded results. The contract and passing
cases are not a formal refinement proof or qualification of deferred targets.

## Target admission

`Q={unconfigured,selected,compiler_checked,admitted,rejected}`;
`Q0={unconfigured}`. `D` contains the CMake target OS, explicit architecture/SDK/
deployment options, compiler target macros, selected backend and compile-time
operation descriptors. `Modes={macos,linux,windows}` is orthogonal to ISA.
`Sigma` contains configuration, compiler probing and backend inclusion.
`Out` is an admitted build configuration or an explicit configuration/compile error.

| Transition | Guard, effect and outcome |
| --- | --- |
| unconfigured -> selected | Select from the CMake target system: Darwin -> macOS/POSIX, Linux -> Linux/POSIX, Windows -> Windows/native. Other targets reject explicitly. Report the selected target and macOS-first verification policy. |
| unconfigured -> rejected | A CMake cross-compiling configuration rejects explicitly: current grammar/audit generators must be host-runnable. A future bootstrap/emulator contract is separate work. |
| selected -> compiler_checked | Compile a private target descriptor with the configured compiler/SDK. Its detected OS must equal the selected OS. Apple detection admits macOS only, rejecting other Apple families including Catalyst. A failed probe rejects the configuration. |
| compiler_checked -> admitted | Include exactly one backend at compile time. Never infer current hardware support for an instruction from an OS name. |
| any admission failure -> rejected | No successful configuration or supported-platform claim is emitted. Source availability and compile success do not imply native qualification. |

Compile-time descriptors identify OS, backend family, file sync primitive,
directory sync implementation and positional-versus-shared-seek I/O. They describe
the compiled source path, not a live filesystem's capabilities or durability.
No descriptor is serialized or added to the public database ABI.

## Owned native file refinement

`Q={unopened,owned,operating,destroyed}`, `Q0={unopened}`. `D` contains exactly one
native descriptor/handle, borrowed request spans, offsets, native error/transfer
state and, in a dedicated test variant only, observer state. The enclosing VFS
model retains the detailed guards and outcomes. Handles are externally serialized;
the Windows seek-and-transfer path is not concurrent positional I/O.

| Transition | Guard, effect and outcome |
| --- | --- |
| unopened -> owned | The common facade delegates one open attempt on a fresh backend owner. Preserve new/existing classification, native flags and checked error conversion. |
| owned -> operating -> owned | Delegate lock/size/read/write/resize/sync to the selected backend; preserve transfer loops, EINTR handling, success and failure effects. A prefix may be transferred before error. |
| observed write/resize/sync | In the test variant, intercept before delegation and after full success. Prefix injection shortens only that request, emits partial completion and fails/stops as specified by the existing fault model. No observer branch or TLS state is compiled into production. |
| owned -> destroyed | Destroy the owning backend exactly once. Preserve best-effort close behavior; no qualified close-error handling is introduced. |

**PLAT-1:** the facade contains its backend by value, with no virtual calls,
runtime OS dispatch, pimpl allocation or new shared mutable platform authority.
It and its backend remain noncopyable and nonmovable. Borrowed spans do not escape
a call. Default destruction delegates native ownership release exactly once.
**PLAT-2:** target extraction preserves syscall arguments, loops, error classes,
format bytes, publication and synchronization ordering. macOS/Linux share POSIX
code until measured, contract-preserving specialization is justified.
**PLAT-3:** macOS `F_FULLFSYNC`, Linux `fsync`, `FlushFileBuffers` and Windows' unqualified directory no-op
remain distinct descriptors. No equivalence of physical durability is assumed.
**PLAT-4:** SQL/catalog/transaction code includes no native backend directly.
Within the scanned `include/` and `src/` core, known OS/ISA headers, platform
macros and native API names are restricted to `src/platform/` by a maintained
lexical source rule. Native test and host-tool dependencies are outside that
portable-core rule. The common VFS may include
only the platform selector; direct backend includes are rejected elsewhere.
Comments and complete literals do not count as native dependencies. The guard
must preserve include operands for inspection without treating `<new>` as a raw
allocation expression. Nonliteral include operands in the portable core reject
as uninspectable dependencies. Macro aliasing, transitive SDK dependencies, unknown APIs
and complete semantic portability remain review obligations.

The experimental Metal bridge adds a source-inventory refinement to PLAT-4.
The formatter and source guard scan Objective-C++ bridge translation units.
An Objective-C++ production unit outside `src/platform/` or a literal Metal
framework inclusion (`#include` or `#import`) from portable core is rejected.
The standard C++ interface exposed to the experimental tools carries only
portable value and ownership types. An ordinary build does not enable the
bridge language or link the framework. The optional native build enables ARC
in the bridge, and its device-admission and resource transitions are defined
in the Metal filter model.

## Optimization modes and admission obligations

The portable reference remains available for native specializations. The
macOS arm64 [snapshot checksum](snapshot-checksum-selection.md) and [SQL
quoted-token](sql-quote-scan.md) adapters select their instruction paths at
compile time. The [Metal filter](metal-bigint-filter.md) is a separate opt-in
experiment over packed inputs.
An optimization has to preserve public semantics and the wire representation.
Choose explicit bounds, workload and error behavior before code; compare with the
reference before selecting it by default. A generalization adds/reviews an adapter
and target admission without forking SQL, catalog, WAL or persisted page formats.

The [macOS sync refinement](macos-sync.md) supersedes this model's earlier
`fsync` file baseline. Current qualification priority is macOS, with existing local evidence on arm64.
macOS x86_64, Linux and Windows require their own native campaigns. General
runtime CPU feature dispatch, platform durability, exhaustive syscall failures
and qualified cross-platform equivalence remain open.

## Verification plan

Check native compiler/target agreement and scoped positive/negative source-policy
fixtures, including comments/literals, permitted adapter includes and forbidden
backend leakage. Configuration regressions require unsupported targets and
cross-build modes to fail at their intended guards rather than unrelated errors.
Run the same common native-file contract tests on each admitted
platform: ownership/exclusive reopen, nonzero-offset byte transfers, EOF errors,
resize and synchronization results. Run the complete local ASan/UBSan suite,
snapshot interruption matrix and installed consumer after extraction; static
analysis checks the changed ownership/error boundary. Keep the recorded native
fault trace counts and exact old/new outcomes unchanged. Inspect the optimized
facade path for absence of virtual/runtime-OS dispatch and compare the existing
bounded commit workload only if reporting a performance result. A passing local
campaign does not qualify the deferred platforms or physical durability.
