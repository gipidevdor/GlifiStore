# V3 typed pages and atomic staging on macOS arm64

Native Apple M4, APFS, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0,
C++23, CMake 4.5.0 and Ninja 1.13.2. The Debug sanitizer profile
enables experimental Metal and the optional SQL reference suite. The
isolated source is `af0d1fec6478f5060110a758b9dbb62a63622e45` plus the
[verified patch](verified-source.patch). The [source inventory](SOURCE_SHA256SUMS)
binds the changed build inputs. The isolation excludes independent parallel-engine
and test-campaign work present in the shared checkout.

| Witness | Checked behavior |
| --- | --- |
| `v3_storage` and `v3_epoch` | Clean pins retain immutable bytes past file close. Exact versions and roles, capacity, poison, release on another thread, and the oldest registered root under concurrent release have dedicated cases. |
| `v3_allocation` | Canonical disjoint leaf ranges and retirements. Private claims and reclamation check the durable-anchor, live-reader and redo horizons and exact drained physical incarnations. |
| `v3_catalog_tree`, `v3_schema` and `v3_table_descriptor` | Checked byte names, branch fences, staged and reopened descriptor bindings, exact schema metadata through a page boundary, and monotone row identity ranges. |
| `v3_rows`, `v3_row_values`, `v3_overflow` and `v3_primary_index` | Exact typed and envelope bytes, signed keys and signed REAL zero, bounded directory and index traversal, wide rows and values, inherited fences, wrong incarnation rejection and reader errors. A TEXT index may retain an older birth than its stream and must refer to a distinct physical page. |
| `v2_import` capture | Private recovery and exact typed reads for the three checked v2 payload versions with the source main and sidecar preserved. |
| `v2_import` staged graph | Builds one-table destination graphs from one `GSCAT002` row and three `GSCAT003` rows. The latter use overflow TEXT. Reopen follows the real v3 catalog root through schema, descriptor, primary key, directory, row records and overflow. The fixture checks the values and exact REAL bits before installation and after reopening the installed file. |
| `v2_import` install | Refuse an occupied main or sidecar, including a dangling link, and refuse a stage with extra links or dirty redo. An absent stage sidecar cannot alias the final main. A stage sync rejection precedes installation. A returned parent sync failure is indeterminate and leaves an inspectable destination that survives removal of the stage. |

The [decision](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0030-v3-typed-pages-and-offline-publication.md)
keeps the existing native WAL acknowledgment sequence. These witnesses cover the
append-only file and private components. Ordinary SQL still opens v2. Complete
graph verification, the general converter, overflow comparison for catalog names
and primary keys, live SQL updates, and durable page-address reuse remain open.
The native cuts inject returned failures. Physical power-loss qualification and
resource measurements for the live engine remain open.

## Verification records

- [Native ASan and UBSan suite](native-tests.log)
- [Installed package consumer](installed-consumer.log)
- [ThreadSanitizer concurrency suite](tsan-tests.log)
- [Static analysis](analysis.log)
- [Formatting and documentation](format-and-documentation.log)
- [Role coverage test selection](coverage-tests.log) and [coverage report](coverage-report.log)
- [Decoder fuzz run](fuzz.log), [driver](v3-role-fuzz.cpp) and [starting inputs](fuzz-seeds.hex)

## Reproduction

Apply the patch to the stated base. Use the repository's native sanitizer,
ThreadSanitizer, analysis and coverage profiles in the same build directory.
Set `GLIFISTORE_TEST_DIRECTORY` to an existing private scratch directory.
Run the full CTest suite with fatal ASan/UBSan and Metal API validation, the
`concurrency` label under ThreadSanitizer, the static-check target, and
`scripts/verify-install.cmake` with that build directory. The coverage report
merges the per-executable profile files for the changed roles and the
native import fixture. It records branch counts for those files and leaves
unchecked branches visible.

For decoder fuzzing, build the retained driver with LLVM 23.1.5 and
`-std=c++23 -O1 -g -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all`.
Use the repository's `include` and `src` directories, the v3 allocation, catalog
tree, overflow, primary index, row value, rows, schema, table descriptor and
wire sources, and the native snapshot checksum source. Materialize each named
hexadecimal input with `xxd -r -p` and supply the resulting directory as the
corpus. The run uses seed 475344, 20,000 iterations, a 4,096-byte input cap,
a 2-second input deadline, and a 512 MiB RSS limit. The driver seals role
payloads in ordinary v3 envelopes to reach the checked body decoders.
