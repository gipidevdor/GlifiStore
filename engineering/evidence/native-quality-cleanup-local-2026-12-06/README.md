# Native quality and repository cleanup

GFS-EVID-NATIVE-QUALITY-CLEANUP-20261206 covers scoped SQL binding, v3 page
encoding and documentation publication. The accepted [source record](environment.log)
identifies an immutable macOS arm64 verification tree.

| Boundary | Change | Witness |
| --- | --- | --- |
| SELECT with relational scope | Build resolved expressions, names and keys directly from the immutable syntax. Preserve wildcard order, fresh parameter bindings, work admission and the first diagnostic. | The relational integration test executes the same grouped statement three times and verifies the result, pagination and competing errors. The isolated [allocation probe](allocation-scoped-select.log) measures the call after parsing. |
| V3 encoding | Construct the anchor and page images in their successful result. Initialize the occupied staging prefix of records and row directory nodes, including each reserved field. | Compare complete canonical images at zero, short and full extents. [Pattern initialization](wire-pattern.log) exposes unwritten bytes. [Release assembly](wire-codegen.log) shows removal of the 16 KiB stack image and final copy from each encoder. |
| Pages publication | Give the parent ownership of staging and run generation in a child CMake process. Preserve heading fragments in links to the source revision. | Fail on a tool error, a missing guide, an absent asset and a redirected output. Verify the prior bytes and stage cleanup. Inspect the [generated site](pages.log) and [documentation links](documentation-checks.log). |

The allocation probe observes 40 to 35 allocation requests at two projections
and 5,159 to 3,101 requests at 1,024 projections. The latter cumulative request
size drops from 598,448 to 428,040 bytes. The counter covers ordinary
allocations on the calling thread during a single prepared-input execution.
Peak RSS, end-to-end latency and hardware durability are outside this run.
This keeps the benchmark registry and both retained campaigns intact.

The [architecture guide](../../../docs/architecture.md) and
[integration gates](../../../docs/roadmap.md#final-integration-gates) identify
the current v2 live writer, internal v3 paths and offline conversion. Source
models record the state, output and failure boundaries for
[scoped SELECT](../../../docs/spec/models/relational-joins.md#scoped-select-preparation),
[page encoding](../../../docs/spec/models/v3-file-foundation.md),
[row pages](../../../docs/spec/models/v3-row-pages.md) and
[Pages publication](../../../docs/spec/models/documentation-policy.md#pages-publication).

## Reconstruct the verified tree

Apply the compressed binary patch to the named parent in an isolated index.
The [reconstruction check](reconstruction.log) verified that the reconstructed
tree equals the tree in the environment record. The
[source digests](SOURCE_SHA256SUMS) cover the delivered runtime, build, test
and design inputs. The project record and generated status are updated after
verification.

```sh
export GIT_INDEX_FILE=SCRATCH/reconstruction-index
git read-tree 302470ae7b8e69df77ff23c643cae66985e73580
gzip -dc EVIDENCE/source.patch.gz | git apply --cached --whitespace=nowarn
git write-tree
unset GIT_INDEX_FILE
```

For the focused prior comparison, export the parent into `prior-src` and apply
the [preceding consolidation patch](../legacy-consolidation-local-2026-12-06/consolidation.patch).
Check its source digest list before using the prior sources. Compile both
variants of `src/storage/paged/wire.cpp` with
`clang++ -std=c++23 -O3 -Iinclude -Isrc -S`. Examine `encode_anchor` and
`encode_page`. For the allocation witness, use the Release compile database
and the [probe source](allocation-scoped-select.cpp) as shown in its log.

## Native verification

Configure native Ninja Release and Debug with the available reference
dependency, using the versions and the pinned formatter in
[environment.log](environment.log) and the [selected options](native-flags.log).
Run the full CTest suite in Release and in Debug with
`GLIFISTORE_SANITIZERS=ON`, setting
`ASAN_OPTIONS=halt_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` for Debug.
Run `cmake -DBUILD_DIR=BUILD_DIR -P scripts/verify-install.cmake`
against the Release build.

In another Debug build set `GLIFISTORE_THREAD_SANITIZER=ON`, build
`glifistore_race_checks` and `glifistore_concurrent_writer_fault_tests` and
run serial CTest with `TSAN_OPTIONS=halt_on_error=1`. Select
`-L '^concurrency$'` and then `-R '^concurrent_writer_fault$'`.
Build `glifistore_static_checks` separately with
`GLIFISTORE_STATIC_ANALYSIS=ON`.

Run the pinned formatter in both modes and `cmake -P scripts/check-documentation.cmake`.
Generate documentation in a disposable source copy with
`cmake -P scripts/build-pages.cmake`.

The [Release](release-tests.log) and [ASan/UBSan](sanitizers-tests.log)
profiles passed 91 tests each. [ThreadSanitizer](races-tests.log) passed
14 entries and the [writer fault selection](races-writer-tests.log) passed two.
The [static analysis gate](analysis.log), [pinned formatter](format.log) and
[installed consumer](installed-consumer.log) passed. The repository link audit
and removal of an archived generated compilation database are recorded in
[documentation-checks.log](documentation-checks.log).
