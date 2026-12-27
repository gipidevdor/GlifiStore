# Native V3 file and catalog admission

The [catalog admission model](../../../docs/spec/models/v3-live-catalog-preparation.md)
and [cutover decision](../../../docs/adr/0048-v3-sql-cutover.md) govern this
local verification. Native macOS 27.2.1 (26B131), Mac16,3, arm64, Apple Clang
21.0.0, Homebrew LLVM 23.1.6 and CMake 4.5.1.

- New V3 file admission uses exclusive, no-replace creation. Reopen retains
  the recorded identity. An earlier envelope leaves its main and WAL intact.
- Native catalog additions use the existing V3 WAL. SQL-parsed values are
  encoded as typed rows and indexes, then read after durable reopen. Existing
  table descriptors retain their addresses and logical identities.
- An indexed hit follows one directory path and checks the record slot, row
  identity, revision and key. An indexed miss reads no row records. The
  witnesses include overflow TEXT and bounded page and row admissions.
- V3 schemas retain ordered composite key ordinals. Tests check exact
  bytes, malformed members, independent byte budgets and the first rejected
  member across chunk boundaries.
- The retired offline converter, V2 source copy and staged import publisher
  are preserved in [historical Git](https://github.com/gipidevdor/GlifiStore/tree/d643080ca8a94b268651197f71570a745f664a0c).
  V3 catalog traversal requires an identity checkpoint for every nonnull
  catalog. Typed coverage moved to the active native writer.

The public SQL path still uses the snapshot writer. This evidence covers
the V3 preparation, open, publication and read primitives. General SQL
mutations, compound indexes, segment ownership, reclamation and public
cutover retain their own gates.

## Verification

- [Release](release-tests.log) passed seven focused checks.
- [ASan/UBSan](verify-tests.log) passed 89 checks. The [installed consumer](verify-consumer.log) passed separately.
- [ThreadSanitizer](races-tests.log) passed 16 checks.
- [Static analysis](analyze-build.log) passed across the enabled targets.

[Source digests](SOURCE_SHA256SUMS) · [Artifact digests](SHA256SUMS)

## Reproduce

Run the Release targets for paged storage, schema, catalog identity, catalog
reader, catalog writer and writer values. Use the
[recorded reference library options](build-configuration.txt) during
configuration and run the integrated profiles.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
record=engineering/evidence/native-v3-catalog-admission-local-2026-12-07
cmake --preset release -G Ninja \
  "$(sed -n 's/^reference-include-option=//p' "$record/build-configuration.txt")" \
  "$(sed -n 's/^reference-library-option=//p' "$record/build-configuration.txt")"
cmake --build --preset release --target glifistore_paged_storage_tests \
  glifistore_paged_schema_tests glifistore_paged_catalog_identity_tests \
  glifistore_paged_catalog_reader_tests glifistore_paged_catalog_writer_tests \
  glifistore_paged_catalog_writer_values_tests
ctest --preset release -R '^paged_(storage|schema|catalog_identity|catalog_reader|catalog_writer|catalog_writer_values)$'
scripts/dev.sh verify
scripts/dev.sh races
scripts/dev.sh analyze
cmake -P scripts/check-documentation.cmake
```
