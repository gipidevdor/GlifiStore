# Apple-only native target admission

- Status: prior contract reviewed on 2026-11-30 before implementation.
- Authority: [ADR 0029](../../adr/0029-apple-only-product.md).

## States, modes and outcomes

The build invocation owns a configured target OS and compiler/SDK identity. States
are `requested`, `target_checked`, `compiler_checked`, `admitted`, `rejected`.
The only admitted product mode is a native macOS build. Apple silicon and Intel
are distinct ISA populations; OS admission does not qualify either population.

| Guard and event | Transition and effect |
| --- | --- |
| Non-Apple OS, unsupported Apple OS, or cross-build request | Reject configuration before compiling product targets. |
| Native macOS configuration | Enter `target_checked`; compile the real private target header against the selected SDK. |
| Compiler target is not unambiguous macOS | Reject; no fallback backend is selected. |
| Configured and compiler/SDK targets agree on macOS | Enter `admitted`; select the single Darwin file backend. |
| Direct unsupported compilation bypasses CMake | Private target-header guard rejects the translation unit. |

## Invariants and refinement review

- **APPLE-1:** no supported build or private target header selects a non-Apple
  backend. Remove its implementation rather than retaining a dormant support path.
- **APPLE-2:** the native backend retains positional I/O, exclusive ownership,
  checked offsets, error mapping, EINTR retry, full file sync and directory sync.
  This is a source-selection refactoring, not a persistence or recovery redesign.
- **APPLE-3:** deployment does not depend on the developer's local CPU or VM page
  size. Public engine headers expose C++23 ownership, not native SDK types.
- **APPLE-4:** mobile/simulator/cross configurations are rejected explicitly
  until their host-tool and runtime contracts exist; Apple branding is not admission.

Review maps configuration and compile-only target guards to APPLE-1/4, the
unchanged Darwin file-operation correspondence to APPLE-2, and the retained
codec/ISA boundary to APPLE-3. Native VFS, synchronization, fault, concurrency,
installed-consumer and rejected-configuration witnesses are required. These
bounded checks do not prove all schedules, filesystems or physical durability.
