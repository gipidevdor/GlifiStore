# Shared schema name resolution

Native Release observations on an Apple M4, arm64, macOS 27.2.1 (26B131)
and Apple Clang 21.0.0 (clang-2100.4.1.1). The control is the clean
`8313d2e3eea3cd78dfa2559aefedeeca3f20eb91` checkout. The candidate is the
integrated source of this campaign. The public probes use an in-memory
database with one worker and three existing rows.

The runs cover 16, 256, 257, 4,096 and 10,000 definitions. Each of the
225 pairs checked operation counts and result signatures. Each process
also checked the actual ordinal, exact typed row, affected row count or
diagnostic as appropriate. Case order was shuffled deterministically and
the pair order alternated. Timers exclude fixture creation and first
invocation, except that the adoption microbenchmark times installation
of already prepared column vectors. Measurements are arithmetic means
within each sample and medians across the nine samples.

| Operation | Width | Control | Candidate |
| --- | ---: | ---: | ---: |
| Public SELECT with an explicit projection and primary-key predicate | 16 | 0.435 µs | 0.450 µs |
| Public SELECT | 256 | 0.999 µs | 1.034 µs |
| Public SELECT | 257 | 37.677 µs | 0.614 µs |
| Public SELECT | 4,096 | 837.982 µs | 0.759 µs |
| Public SELECT | 10,000 | 2,178.601 µs | 0.741 µs |
| UPDATE of 64 named columns with an absent key | 10,000 | 3,956.661 µs | 14.201 µs |
| INSERT with 64 named columns followed by one unknown name | 10,000 | 2,043.397 µs | 61.094 µs |
| DML-style name lookup, including occasional misses | 10,000 | 14.427 µs | 0.198 µs |
| Installation of a prepared schema | 10,000 | 0.054 µs | 797.327 µs |

For widths above 256, each lookup, SELECT, UPDATE and INSERT workload
improved in every pair. The 16- and 256-column controls ranged from
approximately equal to 3.5% slower among the public operations. The
10,000-column candidate adds 20,000 bytes for the shared ordinal array,
plus normal allocation and owner overhead. At that width the recorded
median process peak RSS for the SELECT probe was 576 KiB lower. The
adoption probe concurrently holds 128 distinct schema owners and its
median process peak RSS was 2,752 KiB higher. Peak RSS includes runtime,
allocator, fixture and setup costs. Write commits and disk reopen are
outside the timed workloads.

## Reproduction

Set `control_tree` to a clean worktree at the control revision, `candidate_tree`
to a checkout of the candidate sources and `evidence_dir` to the absolute path
of this directory. The pinned project formatter must be available to both
builds through the `CLANG_FORMAT` environment variable or installed in
each tree. Build with the native compiler and a directory outside the
source tree for each variant.

```sh
cmake -S "$control_tree" -B "$control_build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake -S "$candidate_tree" -B "$candidate_build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$control_build" --target glifistore_engine --parallel 3
cmake --build "$candidate_build" --target glifistore_capacity_tests --parallel 3

link_probe() {
    xcrun clang++ -O3 -DNDEBUG -std=c++23 -arch arm64 \
        -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow \
        -Wold-style-cast -Werror=unused-result -I "$1/include" -I "$1/src" \
        "$evidence_dir/wide-schema-measure.cpp" \
        "$2/libglifistore_engine.a" "$2/libglifistore_storage.a" \
        "$2/libglifistore_grammar.a" "$2/libglifistore_foundation.a" \
        -framework CoreFoundation -o "$3"
}
link_probe "$control_tree" "$control_build" "$control_probe"
link_probe "$candidate_tree" "$candidate_build" "$candidate_probe"
python3 "$evidence_dir/run-wide-schema.py" "$control_probe" "$candidate_probe"
ctest --test-dir "$candidate_build" -R '^capacity$' --output-on-failure
```

[Raw observations](https://github.com/gipidevdor/GlifiStore/blob/b0681f3a5d3562569d510836bbc1f73f1884c6cc/engineering/evidence/native-bounded-design-local-2026-12-02/schema/observations.csv) · [Paired runner](run-wide-schema.py) ·
[Probe source](wide-schema-measure.cpp)
