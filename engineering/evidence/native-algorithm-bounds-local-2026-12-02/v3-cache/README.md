# Indexed v3 page cache

Native Release comparison on Apple M4 with the same prior storage library
sources. The candidate replaces the implementation of the v3 page owner and
adds its corresponding validation fixture. The control file is the pre-review
source at the parent campaign's recorded revision and patch.

The runner uses 90 paired processes. A single scratch file contains checked page
images plus its root and catalog. It warms a cache outside each timed interval.
The hits trace makes 16,384 deterministic random accesses to resident immutable
pages and checks that every borrow identifies its warmed image. The churn
trace performs 2,048 reads in cyclic order over one page more than the cache,
starting with an absent page. Pairs check exact visit counts and payload sums.
The project storage test also checks the complete page bytes, exact LRU
selection across a failed staged read, same-ID replacement, independent pin
lifetimes and fault outcomes. Timings exclude cache setup and native sync,
and process RSS includes setup and the complete cache payload.

| Workload | Frames | Control ns/op | Candidate ns/op | Paired median peak RSS delta |
| --- | ---: | ---: | ---: | ---: |
| Hits | 12 | 35.5 | 36.1 | 0 KiB |
| Hits | 17 | 39.2 | 38.3 | 0 KiB |
| Hits | 64 | 77.2 | 50.2 | 0 KiB |
| Hits | 512 | 425.7 | 71.8 | +32 KiB |
| Hits | 4,096 | 13,198.4 | 194.3 | +256 KiB |
| Churn | 64 | 3,141.9 | 3,215.3 | 0 KiB |
| Churn | 2,048 | 12,858.1 | 6,152.7 | +144 KiB |

Build the control at the [campaign control](../README.md) and build an
otherwise identical source tree with the current `src/storage/paged/file.cpp`
and `tests/paged_storage_tests.cpp`. Use CMake Release with native pinned
formatting and build `glifistore_storage` and `glifistore_paged_storage_tests`.
In the following commands, `tree` and `build` select each corresponding
source and build, and `record` is this directory.

```sh
xcrun clang++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -I "$tree/src" -I "$tree/include" \
    "$record/probe.cpp" "$build/libglifistore_storage.a" \
    "$build/libglifistore_foundation.a" -o "$probe"
python3 "$record/run.py" "$control_probe" "$candidate_probe" "$paired_output"
ctest --test-dir "$build" -R '^paged_storage$' --output-on-failure
```

[Raw observations](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/v3-cache/paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/v3-cache/summary.txt) ·
[Release test](release-tests.log) · [Affected source hashes](SOURCE_SHA256SUMS)
