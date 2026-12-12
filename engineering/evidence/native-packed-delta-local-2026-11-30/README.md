# Native packed delta verification

The fixture base is `95a3ac0f411a7e98f1c126982a23f8b9feb0c821`.
The isolated change is identified by the [source manifest](SOURCE_SHA256SUMS)
and [patch](verified-source.patch). The platform was Apple M4 arm64, macOS
27.2.1 (26B131), APFS and Apple Clang 21.0.0 with the macOS 27.2 SDK.
[Environment](environment.log)

The packed blocks retain the existing copy-on-write directory and logical
row order. Wide schemas exercise blocks of two rows and one row. The catalog
checks cover cached point coordinates, duplicate and malformed keys,
immutable readers, TEXT ownership and encoding/reopening of edited deltas.
The file and fault suites cover the v2 commit and recovery paths.
[Operational model](../../../docs/spec/models/delta-row-ownership.md)

The separate wide-schema smoke control ran ordinary public SQL insertion,
an out-of-order key lookup, a later update under a pinned snapshot and exact
aggregates after reopen. With widths of 9, 512, 513 and 10,000 columns, the
verified logical payload dumped from each build matched byte for byte.
[Smoke source](wide-smoke.cpp) · [Baseline](wide-smoke-baseline.log) · [Packed](wide-smoke-candidate.log)

## Observed results

| Build | Checks | Result |
| --- | ---: | --- |
| Isolated Release | 67 | Passed |
| Integrated Release | 67 | Passed |
| ASan/UBSan | 64 | Passed |
| TSan and formatter fixture | 11 | Passed |
| Integrated Release follow-up | 8 | Passed |

[Isolated Release](release-ctest.log) · [Integrated Release](integration-ctest.log) ·
[ASan/UBSan](asan-ubsan.log) · [TSan](tsan.log) · [Integrated follow-up](followup-ctest.log)

## Reproduction

Use the pinned formatter and native Ninja. Apply the source patch to the
fixture base and build in Release with benchmarks and the optional external
comparison enabled for the comparison fixtures. The isolated Release and
integrated Release suites used `ctest --output-on-failure --no-tests=error
--timeout 120` with four and three CTest jobs respectively. Integrated Release
also includes the concurrent memory primary-key UPDATE change and grouped
delta directory. The follow-up covers engine, catalog, capacity, storage,
concurrent writers, offline import, comparison smoke and the mandatory
formatter after adoption of shared table schemas.
[Integrated source hashes](INTEGRATION_SOURCE_SHA256SUMS) · [Follow-up source hashes](FOLLOWUP_SOURCE_SHA256SUMS)

Reuse the isolated build directory with `CMAKE_BUILD_TYPE=Debug`,
`GLIFISTORE_SANITIZERS=ON`, `GLIFISTORE_BENCHMARKS=OFF` and the optional
external comparison disabled. Build all targets and run CTest with four jobs.
For the separate thread campaign disable ASan/UBSan, enable
`GLIFISTORE_THREAD_SANITIZER`, build `glifistore_race_checks` and run the
`concurrency` label with one CTest job.

Compile the smoke source with Apple Clang in C++23 Release with `-Iinclude`.
Link once against each build's engine, storage, grammar and foundation
static libraries, in that order. Run each executable with the same empty
scratch directory and a distinct label. Compare the four payloads per label
using `cmp`. The probe saves only logical payload bytes, since independently
created containers choose their own file identity.
