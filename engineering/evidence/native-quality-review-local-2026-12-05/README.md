# Native review of consolidation and pager failure state

Run on 2026-12-05 on Apple M4 with macOS 27.2.1 (26B131), arm64, Apple Clang
21.0.0 (clang-2100.4.1.1), SDK 27.2, CMake 4.5.1, Ninja 1.13.2 and
clang-format 21.1.8. The baseline was `55972c3dba4aef83706eb39298d5efa12f84f714`.

## Regression controls

The consolidation witness staged writers to an unchanged ROW table, an
already-consolidated COLUMN table and a HYBRID table selected for consolidation.
It checked the two disjoint commits, the retained conflict on the selected
table, the pinned reader and exact data after file reopen. It exercised the
per-table and catalog-wide schedules in memory and on file. The first disjoint
writer failed against the earlier implementation. [Baseline log](consolidation-baseline.log)

The Foundation pager witness injected `std::bad_alloc` while producing an I/O
diagnostic after the selected operation had completed. The cuts covered
allocate, deallocate, write and sync. The witness checked preflight rejection
before I/O, `indeterminate`, rejection before further I/O, the previously
acknowledged allocation count and the reopened file. The first allocation cut
failed against the earlier pager.
[Baseline log](pager-baseline.log)

## Reproduction

Use the native toolchain and pinned formatter. Release and ASan/UBSan run with
the optional SQL reference enabled. The TSan preset selects the concurrency
tests. [Native invocations](commands.log)

To reproduce the first failure, use the baseline with only the updated
`tests/concurrent_writer_tests.cpp`, build `glifistore_concurrent_writer_tests`
and run `ctest --preset release -R '^concurrent_writer$'`. For the pager
control on the baseline, apply only the new fault hook and fault test, build
`glifistore_fault_tests` and run `build/glifistore_fault_tests --witnesses`.

## Native results

- Release passed all 76 checks. [Release log](release.log)
- ASan/UBSan passed 75 of 76 checks on the full run. The metadata check found
  a stale generated report after the traceability update. Regenerating the
  report passed the metadata check and its formatting prerequisite.
  [Full sanitizer run](sanitizers.log), [metadata rerun](sanitizers-metadata.log)
- TSan passed all 11 checks in the concurrency profile. [TSan log](tsan.log)

## Intervening commit at the consolidation boundary

The dedicated `consolidation_interleaving` test runs after segment construction
and before consolidation acquires the commit mutex. A distinct transaction
publishes in that interval. Both per-table and catalog-wide scheduling paths
retain the intervening delta and absorb it on the next consolidation. A
separate insert into a selected table causes a conflict. The test checks exact
generations, pinned reads, the moved offset for a fixed-width edit, and reopen.
Restoring catalog-wide dependency tracking with the observer still installed
reproduces the false conflict. [Negative control](interleaving-negative.log)

The pager fault injection covers returned-error boundaries of the independent
Foundation pager. Physical power loss and scheduler exhaustiveness remain
separate qualification work.

The reverse interleaving passed in Release, ASan/UBSan and TSan. The test-only
observer is consumed before running the intervening writer. The two paths use
the ordinary publication mutex and checked persistence independently.
[Release](interleaving-release.log) · [ASan and UBSan](interleaving-sanitizers.log) ·
[TSan](interleaving-tsan.log) · [Interleaving sources](INTERLEAVING_SOURCE_SHA256SUMS)
