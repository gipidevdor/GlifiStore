# Bounded Foundation buffer-pool directory

The control is the saved working checkout before this review. The candidate
replaces only the buffer-pool translation unit in the native Release probe.
Both variants use the exact same Foundation pager, file bytes, heap operations,
compiler flags and workload order. The directory uses direct indexing when
the admitted page extent is at most three times the frame count. A sparse
directory checks one folded-key hint and can traverse at most 16 compressed
trie branches. The construction metadata is fixed for the life of the pool.
[Model](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/buffer-pool-index.md)

The paired runner retained 132 workload comparisons, 11 per workload. Every
pair matched operation count and the expected page-byte sum, busy count or
capacity total. Dense and sparse fixtures each allocated 513 pages, with
distinct admitted extents of 513 and 65,536. Setup is outside the operation
timers. The sparse shared-home fixture places 16 valid resident IDs in one
bucket of the preceding directory. The absent busy request is allocated and
has the same home in the preceding index. The mixed fixture uses a seeded
sample of 128 of the first 512 IDs. Churn traverses four complete windows
containing 512 valid pages.

| Workload | Frames | Control ns/op | Candidate ns/op | Median paired ratio |
| --- | ---: | ---: | ---: | ---: |
| Tiny hot | 1 | 31.532 | 31.206 | 0.9899 |
| Tiny hot | 8 | 35.688 | 35.702 | 1.0115 |
| Dense hot | 512 | 102.691 | 102.689 | 1.0019 |
| Dense churn | 256 | 1,651.306 | 1,651.225 | 1.0003 |
| Dense all pinned | 512 | 50.684 | 48.946 | 0.9921 |
| Sparse hot, contiguous | 128 | 85.543 | 87.244 | 1.0165 |
| Sparse hot, mixed IDs | 128 | 97.223 | 97.393 | 1.0012 |
| Sparse hot, shared home | 16 | 54.098 | 46.057 | 0.8523 |
| Sparse shared home, all pinned | 16 | 59.666 | 55.036 | 0.9031 |
| Sparse churn | 128 | 1,687.724 | 1,778.361 | 1.0587 |
| Dense pool creation | 512 | 4,797.688 | 4,759.766 | 0.9854 |
| Sparse pool creation | 16,384 | 156,821.208 | 177,880.208 | 1.1219 |

Process peak RSS includes fixture handling, runtime and allocator costs.
During the operation tests median peak RSS was 3,904 to 3,920 KiB on
the dense fixture and 2,416 to 2,400 KiB on the sparse fixture. The dense
metadata test holds 512 pools at once, with median process peak RSS of
17,840 and 17,520 KiB respectively. The sparse metadata test holds 24 pools
at maximum frame capacity, with medians of 25,728 and 28,048 KiB.
Preallocating the trie adds at most 96 KiB per maximum sparse pool.
The [source hashes](source-sha256.txt) identify the exact modified files.
The [Release test](release-tests.log) checks the highest admitted ID,
full sparse reuse and 6,000 exact mixed-lifetime operations against a
linear LRU oracle. The [scoped sanitizer test](scoped-asan-ubsan.log)
instruments that test and the replacement pool translation unit.
[Raw pairs](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/buffer/paired.csv) · [RSS results](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/buffer/peak.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/7d8ee188f3c2c7e837c3e19bc9bf42fb43cc3649/engineering/evidence/native-algorithm-bounds-local-2026-12-02/buffer/summary.csv)

## Reproduction

Point `control_tree` at the saved pre-review source or revision
`8313d2e3eea3cd78dfa2559aefedeeca3f20eb91`, which has the identical compared
buffer and Foundation pager inputs. Point `candidate_tree` at the accepted
checkout and `evidence_dir` at this directory. Use fresh scratch
paths for `control_build` and `probe_dir`. Run with the pinned formatter
available to the build.

```sh
cmake -S "$control_tree" -B "$control_build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$control_build" --target glifistore_storage
mkdir -p "$probe_dir"

clang_release() {
    xcrun clang++ -std=c++23 -O3 -DNDEBUG -arch arm64 +        -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow +        -Wold-style-cast -Werror=unused-result "$@"
}
link_probe() {
    clang_release -I"$control_tree/include" "$evidence_dir/probe.cpp" "$@" +        "$control_build/libglifistore_storage.a" +        "$control_build/libglifistore_foundation.a"
}
clang_release -I"$candidate_tree/src" -I"$candidate_tree/include" -c +    "$candidate_tree/src/storage/buffer/buffer_pool.cpp" +    -o "$probe_dir/candidate-buffer.o"
link_probe -o "$probe_dir/control-probe"
link_probe "$probe_dir/candidate-buffer.o" -o "$probe_dir/candidate-probe"
"$probe_dir/control-probe" seed dense "$probe_dir/dense.pages"
"$probe_dir/control-probe" seed sparse "$probe_dir/sparse.pages"
python3 "$evidence_dir/run.py" "$probe_dir" 11
```
