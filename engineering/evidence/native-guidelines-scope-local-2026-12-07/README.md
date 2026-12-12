# Native C++ Core Guidelines coverage

GFS-EVID-NATIVE-GUIDELINES-20261207 checks the working-tree refinement of
`d643080ca8a94b268651197f71570a745f664a0c` on native macOS arm64. Apply the
[candidate patch](candidate.patch.gz) to that base and verify the
[source digests](SOURCE_SHA256SUMS) to reconstruct the checked inputs.

The [source gate model](../../../docs/spec/models/native-cpp-policy-gate.md)
defines which inputs are scanned and when a native build can continue. Its
inventory contains the same 222 owned files as the formatter. The checker
and Foundation are the build bootstrap. The checker scans those sources
alongside the other owned files before releasing the dependent targets.

The allocation and process-cut fixtures retain restricted primitives so
they can exercise failure boundaries. The expanded analyzer also reaches
tests of documented move postconditions and failed consuming operations.
The test comments tie each diagnostic suppression to its exact expression
and its checked postcondition. Other repairs remove unused bindings, make a
test conversion explicit and keep a synthetic implicit conversion only
where it is part of the test input.

Storage, catalog, SQL preparation, native I/O and Dispatch reuse the shared
allocation-safe error constructor. Metal context creation keeps its selected
`limit` error when the diagnostic cannot allocate. The parser carries the
admitted output extent through sparse quote decoding. The persisted format,
I/O sequence and nominal diagnostics follow their existing contracts.

## Verification

| Check | Result |
| --- | --- |
| Lexical checker | Same result with one and four participants. The explicit test-disabled build rejects an owned fixture, admits the upstream exclusion and rechecks an added fuzz source. A separate witness rejects a symlink. [Gate log](gate.log) |
| Static analysis | The isolated candidate passed 184 analyzer compile commands covering all 123 authored translation units, including three Objective-C++ adapters. The remaining commands cover build variants and independent public-header checks. [Initial findings](analyze-initial.log.gz) · [Isolated build](analyze.log.gz) · [Profile](analyze-profile.log) |
| ASan and UBSan | All 91 tests passed, including the paged epoch allocation-failure regression. The preceding implementation threw `std::bad_alloc` on that regression. [Suite](sanitizers.log) · [Installed consumer](install.log.gz) |
| ThreadSanitizer | All 14 selected entries passed. [Suite](races.log) |
| Metal | The three native Metal tests and their formatting fixture passed in the isolated candidate. [Metal tests](metal.log) |
| Bounded fuzzing | 10,000 SQL frontend, 10,000 catalog decoder and 3,559 snapshot file executions completed within the configured controls. [SQL](fuzz-sql_frontend.log.gz) · [Catalog](fuzz-catalog_decoder.log.gz) · [Snapshot](fuzz-snapshot_file.log.gz) |

## Reproduction

Configure the native `analyze` preset, then build
`glifistore_static_checks` in the same build tree. Select the pinned formatter
and point `CMAKE_PREFIX_PATH` at the independent reference development library.
Run the `metal` CTest label from that build. The analysis profile includes
all registered native targets in its configuration, including standalone
header units and compile-only fuzz harnesses.

Run the `sanitizers` preset and its complete CTest selection, then run the
installed-consumer check. Run the separate `tsan` preset and the
`concurrency` label. The `fuzz` preset uses the installed complete LLVM
compiler and the seed, input, time and run bounds of the development wrapper.
See the [verification guide](../../../docs/development/verification.md).

For the explicit-target control, place the following native fixture first
under `tests/` in a disposable checkout, with the standard SPDX notices
and pinned formatting. Configure with `BUILD_TESTING=OFF` and build only
`glifistore_assurance`. The gate rejects the addition. Relocating it to
the upstream fixture subtree allows the same build. Adding it under
`fuzzing/` with the `.cppm` extension after a passing build invalidates
the successful stamp.

```cpp
int* rejected_owner() {
    return new int{42};
}
```
