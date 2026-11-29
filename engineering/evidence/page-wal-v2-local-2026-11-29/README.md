# Incremental page WAL v2: committed-source campaign

Accepted native verification ran in a separate clean detached worktree at commit
`54b5bbdc78adc8ba04bdbf7135ca17991240a1f7`, tree
`16642d099f462d4bfc014e2c9213b0a73c17e512`, parent
`915e559682026efef91f264a0f547862fc9faede`. The local ref is
`refs/glifistore/verification/page-wal-20261129`. The user's branch/index were not
changed by creating this source-only commit. [SOURCE_IDENTITY](SOURCE_IDENTITY.txt)
and [source hashes](SOURCE_SHA256SUMS) identify the inputs.

The [full-index patch](tested-source.patch), applied to an isolated index starting
at the named parent, reproduced the exact accepted tree ID. It makes the frozen
inputs reconstructible without requiring the unpublished local ref. Final models,
requirement statuses and these evidence files are reports written after the run;
they are not silently included in the earlier source identity. Concurrent work
continued in the user's checkout. [DELIVERY_DRIFT](DELIVERY_DRIFT.txt) records
later changed captured files; additional parallel benchmark/model work is outside
this campaign. Storage, sync, file-fuzz and fault-test sources match their accepted
blobs. No test result is attributed to a later whole working tree by association.

## Environment and results

[Environment](environment.log): macOS 27.2.1 (26B131), Apple M4 arm64, 16 GiB,
APFS/internal SSD, native Apple Clang 21.0.0, SDK27.2, C++23, CMake4.5.0,
Ninja1.13.2; LLVM23 for clang-tidy/libFuzzer. All release gates remain open.

- [ASan/UBSan](asan-tests.log): 26/26 tests passed, including v2 independent byte
  fixtures, the changed fault matrix, actual native full sync and isolated native
  error scripts. Fatal-warning/public-header/source-policy checks passed in the
  [build](asan-build.log). The [installed consumer](install-consumer.log) passed.
- [Fault trace](asan-trace.log): 702 injected cases passed: 392 returned errors
  and 310 process cuts, including 328 sampled-prefix cases (a subset, not extra).
  Commit traces are 34/22/26 events for raw grow/empty/SQL. Recovery traces are
  20/20/4/20 for successor, same-generation, incomplete WAL and same-generation
  framed-page repair of an actually corrupted main byte.
- [TSan](tsan-tests.log): five suites passed. Catalog tests are included because
  the captured parallel-engine increment exercises workers there. A suite count
  is not a count of interleavings or proof that reclamation is correct.
- [Analyzer](analyze-build.log): 12 ordinary and four instrumented translation
  units passed scoped clang-tidy. [Tool version](analyze-tool-version.log) retained.
- [Coverage](coverage-report.log): 26 tests passed and 19 separate executable
  reports were produced without merge/export/report diagnostics. Metrics overlap
  across binaries and must not be added or averaged; no MC/DC claim is made.
- [SQL fuzz](fuzz-sql_frontend.log) and [catalog fuzz](fuzz-catalog_decoder.log)
  each completed 10,000 runs. [Complete main/WAL pair fuzz](fuzz-snapshot_file.log)
  completed 2,437 runs in 21 seconds with the configured 10,000-run/20-second
  budget, 4 KiB input cap, seed475344 and ASan/UBSan. These are observed counts,
  not a claim that all three completed 10,000 runs.
- [Formatting](format.log), metadata and source/tree consistency are captured in
  [final checks](final-checks.log). The frozen source stayed clean during accepted
  campaigns. Generated files were confined to ignored/external build/scratch.

## Persistence and requested-byte observations

[ADR0008](../../../docs/adr/0008-incremental-page-wal.md),
[wire v2](../../../docs/spec/storage-v2.md) and the
[prior model](../../../docs/spec/models/incremental-page-wal.md) were written
before the implementation. Pages have fixed logical 16 KiB addresses. WAL stores
complete after-images only for dirty/new pages; all newly visible pages are
framed even when zero. Recovery validates the full WAL and reconstructs/checks
the whole target before any main mutation, before attempting the old payload CRC.
Same-generation replay reapplies frames. V1 is rejected unchanged with
`unsupported`; migration is separate work.

The [byte-budget contract](../../../docs/spec/models/incremental-page-wal-verification.md)
and trace measure successful logical VFS write requests, outside latency timing:

| Fixed-size update | Main data | Two roots | WAL | Main growth |
| --- | ---: | ---: | ---: | ---: |
| Raw 64 KiB payload, one changed byte | 16,384 | 32,768 | 16,560 | 0 |
| Raw 1 MiB payload, one changed byte | 16,384 | 32,768 | 16,560 | 0 |
| Raw 4 MiB payload, one changed byte | 16,384 | 32,768 | 16,560 | 0 |
| SQL 128 rows/4 MiB text, one tick UPDATE | 32,768 | 32,768 | 32,960 | 0 |

The SQL payload changes its catalog generation and one row value, requiring two
data pages in this fixture. These are requested bytes, not total filesystem,
journal, firmware or device writes. Large variable-width changes may dirty many
pages. Catalog encoding, byte comparison and complete payload CRC remain linear
CPU work. Main physical high-water storage is retained on shrink; no secure erase
or reclamation guarantee is introduced. The separate pager is not yet SQL storage.

## macOS synchronization and latency

[ADR0009](../../../docs/adr/0009-macos-full-sync.md) selects direct
`fcntl(F_FULLFSYNC)` for macOS files, with EINTR retry and no weaker fallback.
The native VFS tests observed real successful calls on this filesystem. A separate
single-translation-unit test scripts success, positive return, interruptions and
terminal errors without linking mixed substituted/ordinary backend definitions.
Directory fsync remains a separate operation and is not full-file qualification.

The historical Release run used the same frozen code with full sync and three
samples per mode and size. At 4 MiB, medians were 36.956 ms raw, 38.060 ms staged SQL
commit and 39.000 ms SQL execute. At zero requested text the SQL medians were
19.734/19.053 ms. Full sync has substantial observed cost, and CPU work still
grows with payload bytes. Earlier fsync-only numbers are not a durability-matched
speedup comparison.

The Release logs and raw latency samples are archived in the original Git
revision. [Release core configuration][release-config] ·
[Release core build][release-build] · [45 raw latency samples][release-results]

The [initial optional-benchmark configure attempt](benchmark-configure-first-rejected.log)
failed because the captured concurrent CMake file named a not-yet-present
`benchmarks/select_rss.cpp`. No frozen sources were changed. Configure the core
with benchmarks disabled, build Engine, then compile the already committed
`benchmarks/commit_cost.cpp` against those optimized libraries as recorded below.
This does not qualify that unrelated unfinished optional target.

```sh
cmake --fresh --preset release -G Ninja -DCMAKE_CXX_COMPILER=/usr/bin/clang++ \
  -DBUILD_TESTING=OFF -DGLIFISTORE_BENCHMARKS=OFF
cmake --build --preset release --target glifistore_engine
/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -Iinclude benchmarks/commit_cost.cpp \
  build/libglifistore_engine.a build/libglifistore_storage.a \
  build/libglifistore_grammar.a build/libglifistore_foundation.a \
  -pthread -o /owned/scratch/commit-benchmark-v2
```

## Reproduction and limits

Use [committed-tree verification](../../../docs/development/immutable-verification.md).
From the reconstructed source checkout, sequentially run `scripts/dev.sh verify`,
`analyze`, `races`, `coverage` and `fuzz`; use the exact pinned external
`CLANG_FORMAT`, native `CXX=/usr/bin/clang++` and complete
`GLIFISTORE_FUZZ_CXX=/opt/homebrew/opt/llvm/bin/clang++` where appropriate. Scratch
was explicitly selected with `GLIFISTORE_TEST_DIRECTORY`. Run logs record the
actual commands, tools and outcomes. Final snapshot-file corpus is retained under
`fuzz-corpus/snapshot_file`; deterministic canonical seed bytes improve replay,
but a wall-time budget does not imply an identical mutation sequence/count.

Selected [storage](coverage/coverage-storage.txt),
[fault](coverage/coverage-fault.txt) and
[sync](coverage/coverage-macos-sync.txt) source annotations show exercised/missed
paths. Native read/size failures, allocation/diagnostic failures, all device and
signal schedules and arbitrary large file combinations remain unqualified.
Logical fault cuts do not enumerate internal kernel calls. Abrupt children do not
normally flush coverage profiles. CRC32C is not authentication; arbitrary damage
can fail closed rather than return old/new. Physical power loss, directory/device
durability, concurrency refinement proofs and GFS-HAZ-005 remain open.

No independent security audit or absence-of-vulnerabilities proof is claimed.
Recoverable allocation exceptions are not yet uniformly translated throughout
the entire engine. Integrity inventories [SHA256SUMS](SHA256SUMS) and
[CONTRACT_SHA256SUMS](CONTRACT_SHA256SUMS) protect retained artifacts/final reports;
they are separate from the frozen code identity. Check the historical contract
manifest against the [original publication][wal-v2-publication].

`report-project.json` and `report-status.md` capture the post-run ledger separately.
An early current-workspace metadata check encountered a still-missing document
from parallel work ([transient log](metadata-first-transient.log)); the later
[current check](current-metadata.log) passed after that work supplied its file.
This was separate from the clean frozen campaign's metadata check.

[Cleanup](cleanup.log) removed 66,620 KiB (about 65.1 MiB) of owned detached
worktree/build/cache allocation. The verification ref, reconstructing patch,
final file corpus and evidence remain; other worktrees and dependencies were kept.

[release-config]: https://github.com/gipidevdor/GlifiStore/blob/84ce24388977f22d060583578a6e7bd6a17f0e23/engineering/evidence/page-wal-v2-local-2026-11-29/configure-release-core.log
[release-build]: https://github.com/gipidevdor/GlifiStore/blob/84ce24388977f22d060583578a6e7bd6a17f0e23/engineering/evidence/page-wal-v2-local-2026-11-29/build-release-core.log
[release-results]: https://github.com/gipidevdor/GlifiStore/blob/84ce24388977f22d060583578a6e7bd6a17f0e23/engineering/evidence/page-wal-v2-local-2026-11-29/commit-cost-v2.csv
[wal-v2-publication]: https://github.com/gipidevdor/GlifiStore/tree/84ce24388977f22d060583578a6e7bd6a17f0e23
