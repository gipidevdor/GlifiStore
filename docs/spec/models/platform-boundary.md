# Apple-only platform boundary and optimization policy

- Status: prior contract implemented and locally exercised on the recorded macOS arm64 target
- Requirements: GFS-PLATFORM-001, GFS-MACOS-001, GFS-STORAGE-001, GFS-CPP-POLICY-001
- Decision [ADR 0029](../../adr/0029-apple-only-product.md)
- Composition: [Native VFS model](storage-foundation.md#native-file-and-vfs),
  [V3 recovery and faults](v3-file-foundation.md),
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
operation descriptors. `Modes={macos}` is orthogonal to ISA. The
[Apple-only model](apple-only-admission.md) supplies the revised target guards.
`Sigma` contains configuration, compiler probing and backend inclusion.
`Out` is an admitted build configuration or an explicit configuration/compile error.

| Transition | Guard, effect and outcome |
| --- | --- |
| unconfigured -> selected | Select native macOS from CMake target Darwin and its single Darwin backend. Non-Apple and unsupported Apple targets reject explicitly. Report the admitted target and backend. |
| unconfigured -> rejected | A CMake cross-compiling configuration rejects explicitly: current grammar/audit generators must be host-runnable. A future bootstrap/emulator contract is separate work. |
| selected -> compiler_checked | Compile a private target descriptor with the configured compiler/SDK. Its detected OS must equal the selected OS. Apple detection admits macOS only, rejecting other Apple families including Catalyst. A failed probe rejects the configuration. |
| compiler_checked -> admitted | Include exactly one backend at compile time. Never infer current hardware support for an instruction from an OS name. |
| any admission failure -> rejected | No successful configuration or supported-platform claim is emitted. Source availability and compile success do not imply native qualification. |

Compile-time descriptors identify OS, backend family, file sync primitive,
directory sync implementation and positional I/O. They describe
the compiled source path, not a live filesystem's capabilities or durability.
No descriptor is serialized or added to the public database ABI.

## Owned native file refinement

`Q={unopened,owned,operating,destroyed}`, `Q0={unopened}`. `D` contains exactly one
native descriptor/handle, borrowed request spans, offsets, native error/transfer
state and, in a dedicated test variant only, observer state. The enclosing VFS
model retains the detailed guards and outcomes. Handles are externally serialized;
the Darwin backend uses positional reads and writes.

| Transition | Guard, effect and outcome |
| --- | --- |
| unopened -> owned | The facade delegates acquisition to the backend. Existing acquisition checks the actual descriptor type and restores ordinary file status before publishing a regular owner. Preserve new/existing classification, final symlink policy and checked error conversion. |
| owned -> operating -> owned | Delegate lock/size/read/write/resize/sync to the selected backend; preserve transfer loops, EINTR handling, success and failure effects. A prefix may be transferred before error. |
| observed write/resize/sync | In the test variant, intercept before delegation and after full success. Prefix injection shortens only that request, emits partial completion and fails/stops as specified by the existing fault model. No observer branch or TLS state is compiled into production. |
| observed read | In the test variant an observer may explicitly opt into before/after events for admitted exact reads. The default observer stream retains its prior mutation-only events and ordinals. Failure before delegation leaves the destination untouched by this read. Failure after a complete transfer leaves its copied bytes without a successful checked-read result. Prefix-write injection is invalid for reads. The caller must distinguish a reached transport failure from a successfully read but invalid content predicate before authorizing any recovery mutation. |
| owned -> destroyed | Destroy the owning backend exactly once. Preserve best-effort close behavior; no qualified close-error handling is introduced. |

**PLAT-1:** the facade contains its backend by value, with no virtual calls,
runtime OS dispatch, pimpl allocation or new shared mutable platform authority.
It and its backend remain noncopyable and nonmovable. Borrowed spans do not escape
a call. Default destruction delegates native ownership release exactly once.
**PLAT-2:** target extraction preserves syscall arguments, loops, error classes,
format bytes, publication and synchronization ordering. Darwin specialization
requires measured benefit without weakening those contracts.
**PLAT-3:** file synchronization selects macOS `F_FULLFSYNC`; directory
synchronization uses its separate checked `fsync` request. Descriptors do not
establish physical durability on an arbitrary filesystem or device.
**PLAT-4:** SQL/catalog/transaction code includes no native backend directly.
Within the scanned `include/` and `src/` core, known OS/ISA headers, platform
macros and native API names are restricted to `src/platform/` by a maintained
lexical source rule. Native test and host-tool dependencies are outside that
SDK-independent core rule. The common VFS may include
only the platform selector; direct backend includes are rejected elsewhere.
Comments and complete literals do not count as native dependencies. The guard
must preserve include operands for inspection without treating `<new>` as a raw
allocation expression. Nonliteral include operands in the SDK-independent core reject
as uninspectable dependencies. Macro aliasing, transitive SDK dependencies, unknown APIs
and complete semantic equivalence remain review obligations.

The experimental Metal bridge adds a source-inventory refinement to PLAT-4.
The formatter and source guard scan Objective-C++ bridge translation units.
An Objective-C++ production unit outside `src/platform/` or a literal Metal
framework inclusion (`#include` or `#import`) from SDK-independent core is rejected.
The standard C++ interface exposed to the experimental tools carries only
portable value and ownership types. An ordinary build does not enable the
bridge language or link the framework. The optional native build enables ARC
in the bridge, and its device-admission and resource transitions are defined
in the Metal filter model.

## Optimization modes and admission obligations

The portable reference remains available for native specializations. The
macOS arm64 [storage checksum](storage-checksum-selection.md) and [SQL
quoted-token](sql-quote-scan.md) adapters select their instruction paths at
compile time. The [Metal filter](metal-bigint-filter.md) is a separate opt-in
experiment over packed inputs.
An optimization has to preserve public semantics and the wire representation.
Choose explicit bounds, workload and error behavior before code; compare with the
reference before selecting it by default. Additional Apple admission requires its
own model and native evidence without forking SQL, catalog, WAL or persisted pages.

The [macOS sync refinement](macos-sync.md) supersedes this model's earlier
`fsync` file baseline. Current admission is native macOS, with existing local
evidence on arm64. Intel macOS requires its own native campaign; non-Apple ports
are outside scope. General runtime CPU dispatch, physical durability, exhaustive
syscall failures and additional Apple OS admission remain open.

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
campaign does not qualify additional Apple targets or physical durability.
