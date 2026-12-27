# Paged storage conversion, reserve recovery and version-neutral source names

Native Apple M4, APFS, macOS 27.2.1 (26B131), SDK 27.2, Apple Clang 21.0.0,
C++23, CMake 4.5.0 and Ninja 1.13.2. The native Debug sanitizer profile
enables experimental Metal and the optional SQL reference test suite. The
[verified native changes](verified-source.patch) apply over
`7d3ea6d25ce8c877ca595818d90cde38a0141ccd`. The
[source inventory](SOURCE_SHA256SUMS) binds the changed native build inputs.
The existing technical evidence under previous source names remains a record
of its own source baseline.

| Native witness | Checked behavior |
| --- | --- |
| `offline_import` | Read all three checked legacy payload variants under exclusive ownership. Convert the recovered catalog into a private destination and verify exact schema, requested layout, row order, values, primary keys and issued identities before installation. Reopen through the installed main root. Cases cover empty input, 1 MiB binary table names and TEXT primary keys, column base and delta rows, multilevel trees, wide values, quota failure and post-install reconciliation. |
| `paged_catalog_tree`, `paged_primary_index` | Preserve inline node bytes. Compare long keys using their checked schema or row overflow owner and terminate once ordered. Verify full lengths, tied prefixes, owner binding and role fences. |
| `paged_catalog_reader`, `paged_catalog_identity` | Read the bounded typed graph and verify index membership and counts. Check the persisted stable table identity counter, exhaustion, limits, and ownership and schema witnesses. |
| `paged_storage`, `paged_fault` | Keep a reserved address across generations. Consume it with a new incarnation, including a candidate with no file growth. Preserve pinned bytes and reject reacquisition through a stale reference. Check four native returned errors at incomplete redo, torn reused home bytes, torn anchor and both-target anchors against independent file and WAL bytes. |
| `paged_row_update` | Replace one stable row version through a directory with a branch and leaf. Prepare path copies and reopen their published successor while preserving old pages and unrelated rows. |
| `paged_wire`, `storage` | The byte oracles and reopen checks exercise checked physical formats after the source rename. The new names remove format numbers from owned C++ files, namespaces and test targets. |

[Offline conversion decision](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0031-verify-and-install-v3-import.md) ·
[Reserve recovery decision](../../../docs/adr/0032-v3-durable-reserve-credits.md)

The converter, new graph reader, reserve addressing and row writer are
internal. Ordinary SQL uses the existing snapshot owner. Mutation
publication, retirement of live content, native capacity and physical
power-loss qualification remain open. The conversion retains layout
intent and writes the source's logical rows using their paged ROW
placement.

## Verification records

- [Native ASan and UBSan suite](native-tests.log)
- [Installed package consumer](installed-consumer.log)
- [ThreadSanitizer concurrency suite](tsan-tests.log)
- [Static analysis](analysis.log)
- [Formatting, documentation and source names](style.log)
- [Exact native replay and conversion witnesses](fault-witnesses.log)

## Reproduction

Apply the native patch to the stated base and place this README in its
evidence directory for the metadata test. Use the repository's native
sanitizer, ThreadSanitizer and analysis profiles in one build directory.
Set `GLIFISTORE_TEST_DIRECTORY` to an existing private scratch directory.
Run the full CTest suite with fatal ASan/UBSan and Metal API validation,
the `concurrency` label under ThreadSanitizer, the static-check target, and
`scripts/verify-install.cmake` with that build directory. The reference
test build selects the complete native dependency with its memory-limit API.
