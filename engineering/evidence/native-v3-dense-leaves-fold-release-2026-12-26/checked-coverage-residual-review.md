# Changed-source structural review

The integrated native coverage campaign passed 131/131 tests. The retained inventory contains 148 individual raw profiles and 49 separate executable reports. The exact predecessor is `96df6ca639d4dd1dd84b3ba636d48eabe1f3564f`. The production zero-context diff digest is `ca2a5dedf287ef8976e76bacebc5af94f27bf32acea8dd3214955dc8777375c9`. All fourteen production owners have the exact hashes retained in [the changed-line inventory](checked-coverage-changed-lines.json). The exporter checked this inventory before and after the detailed exports. The local reviewer also compared the source-owner bytes with the candidate and integrated checkout. Test-only corrections do not redefine production-line changes.

## Review inventory

[Whole-file scope maps](checked-coverage-files.csv) record 288 file mappings from 31 of the 49 executable summaries. The other eighteen reports have no changed-source file maps. [Function records](checked-coverage-functions.csv) describe 611 binary/source/function mappings, including instantiations and lambda call operators. The [branch inventory](checked-coverage-uncovered-branches.csv) retains 1,702 changed-line branch instances with one or both directions zero in the named executable. A missed condition in one binary is retained even when another binary exercises it. The [sixteen detailed invocations](checked-coverage-detail-invocations.jsonl) return successfully without LLVM diagnostics. The [review command](checked-coverage-reproduction.txt), [program](checked-coverage-review.py) and [log](checked-coverage-review.log) retain the attribution boundary.

A literal changed line can overlap an enclosing mapping whose entry lies outside the diff. The call count identifies the whole mapped callable, including ordinary paths inside it. Region fractions and branch-direction fractions below use only the LLVM mapping intervals intersecting changed lines. A zero denominator in the branch directions means that no branch interval overlaps that edit. This gives no inference about the unchanged remainder of the callable. Counts are inventories, not a merged coverage percentage, branch feasibility result or MC/DC finding.

| Production source | Changed lines | Detailed executable owners of changed functions | Obligation |
| --- | ---: | ---: | --- |
| `include/glifistore/database.hpp` | 7 | 0 | Public release operation declaration and contract |
| `src/catalog/paged_catalog_reader.cpp` | 76 | 11 | Implementation, including mapped inline bodies |
| `src/catalog/paged_catalog_writer.cpp` | 67 | 11 | Implementation, including mapped inline bodies |
| `src/core/database.cpp` | 18 | 11 | Implementation, including mapped inline bodies |
| `src/execution/executor.cpp` | 94 | 11 | Implementation, including mapped inline bodies |
| `src/platform/darwin_file.hpp` | 31 | 16 | Implementation, including mapped inline bodies |
| `src/storage/paged/file.cpp` | 127 | 14 | Implementation, including mapped inline bodies |
| `src/storage/paged/file.hpp` | 2 | 0 | Internal serialized release operation declaration |
| `src/storage/paged/reclamation_census.cpp` | 49 | 14 | Implementation, including mapped inline bodies |
| `src/storage/paged/reclamation_census.hpp` | 5 | 0 | Absent-run visitor alias and traversal declaration |
| `src/storage/paged/row_cursor.cpp` | 16 | 13 | Implementation, including mapped inline bodies |
| `src/storage/paged/rows.hpp` | 8 | 14 | Implementation, including mapped inline bodies |
| `src/vfs/fault_hook.hpp` | 1 | 0 | Fault operation enumeration with the sparse range outcome |
| `src/vfs/native_file.hpp` | 27 | 15 | Implementation, including mapped inline bodies |

The four declaration and enumeration paths remain in the inventory even if an executable maps other neighboring inline code in their files. The ten changed implementation paths have actual detailed function mappings, including the three inline implementation headers. Empty changed-path branch inventories in the VFS and native synchronization binaries do not constitute release-operation execution. Their admitted mappings do not reach the sparse call in these scopes.

## Independent executable witnesses

| Executable | Changed file maps | Changed function records | Branch records with a zero direction |
| --- | ---: | ---: | ---: |
| `glifistore_engine_tests` | 12 | 52 | 132 |
| `glifistore_relational_integration_tests` | 12 | 52 | 149 |
| `glifistore_reference_workloads` | 12 | 52 | 146 |
| `glifistore_v3_public_database_tests` | 12 | 52 | 124 |
| `glifistore_catalog_tests` | 12 | 52 | 151 |
| `glifistore_paged_catalog_writer_tests` | 12 | 52 | 132 |
| `glifistore_paged_catalog_writer_values_tests` | 12 | 52 | 144 |
| `glifistore_paged_catalog_reader_tests` | 12 | 52 | 124 |
| `glifistore_paged_row_cursor_tests` | 7 | 12 | 65 |
| `glifistore_paged_row_update_tests` | 6 | 10 | 61 |
| `glifistore_paged_storage_tests` | 8 | 12 | 53 |
| `glifistore_paged_fault_tests` | 13 | 52 | 127 |
| `glifistore_concurrent_writer_fault_tests` | 13 | 52 | 148 |
| `glifistore_concurrent_writer_tests` | 12 | 52 | 146 |
| `glifistore_vfs_tests` | 2 | 3 | 0 |
| `glifistore_macos_sync_tests` | 1 | 2 | 0 |

The following examples retain the executable owner and the relevant overload. The omitted specializations and zero counts remain in the complete tables.

| Executable | Mapped function or specialization | Calls | Changed regions reached/mapped | Changed branch directions reached/mapped |
| --- | --- | ---: | ---: | ---: |
| `glifistore_paged_catalog_writer_tests` | `replacement_key_ordinal` | 80,136 | 6/6 | 4/4 |
| `glifistore_paged_catalog_writer_tests` | `write_dense_replacement_leaves` | 12 | 25/31 | 15/20 |
| `glifistore_paged_catalog_writer_tests` | `dense leaf flush callback` | 34 | 3/4 | 1/2 |
| `glifistore_paged_catalog_reader_tests` | `require_absence` | 1,854 | 7/7 | 4/4 |
| `glifistore_paged_catalog_reader_tests` | `verify_absent_bigints<2>` | 228 | 10/10 | 5/6 |
| `glifistore_paged_catalog_reader_tests` | `verify_absent_bigints<1>` | 181 | 10/10 | 6/6 |
| `glifistore_paged_catalog_reader_tests` | `TableScan::verify_row` | 4,770 | 8/9 | 4/8 |
| `glifistore_paged_row_cursor_tests` | `RowDirectoryView::covers_table_bounds` | 67 | 7/7 | 6/8 |
| `glifistore_paged_row_cursor_tests` | `RowDirectoryCursor::Impl::visit` | 1,547 | 22/22 | 14/16 |
| `glifistore_engine_tests` | `PagedJoinRows::prefer_pair_storage` | 71 | 16/17 | 13/16 |
| `glifistore_engine_tests` | `PagedJoinRows::append_pair` | 983,775 | 10/14 | 5/10 |
| `glifistore_engine_tests` | `PairFold::append` | 226,880 | 4/4 | 0/0 |
| `glifistore_engine_tests` | `PairFold::representative_pair` | 24 | 6/7 | 5/6 |
| `glifistore_engine_tests` | `terminal_group_order` | 14 | 8/13 | 6/8 |
| `glifistore_engine_tests` | `PairFold::ordered_groups` | 10 | 7/10 | 1/4 |
| `glifistore_engine_tests` | `ordered_groups comparator` | 112 | 4/5 | 2/4 |
| `glifistore_engine_tests` | `reject_execution_work` | 57 | 1/1 | 0/0 |
| `glifistore_engine_tests` | `PagedJoinRows::pair_at` | 802,086 | 11/17 | 4/6 |
| `glifistore_v3_public_database_tests` | `Database::release_unreachable_space` | 4 | 11/14 | 7/10 |
| `glifistore_paged_storage_tests` | `ReclamationCensus::visit_absent_runs` | 7 | 26/30 | 15/18 |
| `glifistore_paged_storage_tests` | `absent run settlement callback` | 21 | 7/7 | 4/4 |
| `glifistore_paged_fault_tests` | `File::release_unreachable_space` | 15 | 64/84 | 38/62 |
| `glifistore_paged_fault_tests` | `extent submission callback` | 12 | 9/11 | 5/8 |
| `glifistore_paged_fault_tests` | `NativeFile::punch_hole (fault owner)` | 12 | 19/31 | 8/12 |
| `glifistore_paged_fault_tests` | `DarwinFile::admit_hole` | 23 | 5/7 | 2/4 |
| `glifistore_paged_fault_tests` | `DarwinFile::punch_hole` | 11 | 6/20 | 2/10 |

## Residual obligations and costs

- **Dense index publication.** The writer witnesses reach the checked key ordinal callback, full-page lookahead, tagged BIGINT leaf encoder, leaf flush and the ordinary fence owner. The six changed ordinal regions and all four mapped ordinal directions execute in the writer binary. `dense_leaf_transfer` uses both row and column fixtures, signed ends of the admitted domain, rejection diagnostics and canonical-byte comparison. A malformed construction owner assertion, an independently rejected typed page append and a failed full-leaf flush remain open in that scope. Safety still requires immutable ownership of the exact source, the unit-step proof and checked sorted ordinals. With N rows and L leaf pages the admitted leaf pass is O(N) scalar work, one bounded leaf scratch owner and O(L) ordinary leaf writes. It omits the second private row-payload fetch and keeps the existing upper fence cost. The ordinary route still bears its own checked row and key I/O. No barrier or durable-generation obligation is removed.
- **Directory and cold misses.** The row cursor reaches every changed `visit` region in its own scope, including the fallback with rejected table bounds. Directory decoding still proves local ordering before whole-leaf admission. `ordered_leaf_rejections` and `replaced_leaf_path` exercise the order of budget exhaustion and later invalid row references, including private frame replacement. An impossible unchecked slot, revision and historical metadata conflicts, selected checked-extent failures and an independently declined unsegmented versus manifested route for the composite shape remain separate obligations. For N reached rows, P checked page visits and V reached payload bytes the absence witness still pays O(N + P + V) time, bounded path, scratch and cache, and each required physical or logical read in its original authority. A checked leaf eliminates repeated bound work, never the authoritative directory exclusion after a cold unproved miss.
- **Terminal grouped JOIN.** The engine scope maps entry to both owner admission and accepted fold capture. It observes 226,880 calls to the common checked fold, 24 representative lookup calls and ten ordered replay calls. It does not show the mandatory comparator budget exhaustion, the multiplicity guard rejection or the optional comparison-mode direction. The exact statement witness checks the accepted comparison boundary and the next rejected projection. Those are different source obligations. The shared `reject_execution_work` helper's 57 calls include ordinary work exhaustion elsewhere. Map-allocation decline, exhausted optional scratch, mismatched private ordinals, missing projection lanes and contradictory completed proof are still open. The [static consumer review](checked-coverage-join-static.md) traces the binding, admission, marker ownership and ordinary controls. For G ≤ 16 matched groups and M admitted pairs the proof retains G source coordinates, charges every match and replays bounded comparison phases. The unadmitted indexed mode retains its complete M coordinates. All source staging, outcome order and first-error obligations remain separate from any measured timing.
- **Serialized physical release.** Public, ordinary storage and injected I/O scopes exercise the maintenance entry, independent checked-graph traversal, absent interval submission and fault boundaries. Census traversal in the storage owner reaches the extent-emission stop, the empty high-water control and successful runs. `release_physical_ranges`, `interrupted_physical_release` and `public_unreachable_release` retain the ordinary/fault distinctions on previous owners, active readers, malformed graphs, physical deallocation and retry. The native fault scope reports zero entries to the Darwin kernel error loop. Unsupported filesystems, interrupted host calls, rejected transfer geometry and a kernel-level failure remain open, distinct from an injected observer refusal. Ledger exclusions, changed stable extents or anchors, selected census scratch failures and allocation/poisoned outcomes still need independent schedules. Even on a partial failure, safe freeing requires every absent range to exclude the two checked anchor boundaries, all active graph addresses, historical root references and reserve credits. With H admitted physical addresses, V graph visits, B bitmap bands and A absent runs, census traversal visits bounded O(ceil(H/64) + V + B + A) words, marks and runs, plus the charged band transfer and ordinary checked graph I/O. Extent size, distinct visited versions and live snapshots remain independent constraints. A successful sparse deallocation preserves logical extent and page ownership. It grants no allocation credit or persistent generation-ordered retirement proof.

The 611 records identify 52 distinct mapping symbols in the detailed inventory. The one instantiation with no observed entry in any selected detailed scope is `PagedTableCursor::Impl::walk_absent` instantiated for the defensive non-TEXT, non-BIGINT branch of `verify_absent_primary` (second record callback). `seek_primary` first requires an admitted BIGINT or TEXT primary index and matching key variant. A TEXT request takes the earlier text loop. A BIGINT request reaches `verify_absent_bigints<1>`. This accounts for the unused specialization under the current checked source contract. New primary domains would require revisiting that static classification. Every other retained symbol has an entry in at least one selected scope. Exact symbol counts do not prove all instantiations in the product or every reachable branch.

This review is local and source-derived. Additional schedules, caller-independent failure injection, compiler and ABI qualification, exhaustive source/branch analysis, full MC/DC, verification independence, APFS-device behavior under power loss and future consumer-shape review remain open under `docs/assurance.md`.
