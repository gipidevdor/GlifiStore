# Native point batches, reopen, buffer metadata and packed BIGINT reads

Baseline `2dd89563ec2561a6d6f56285de8ef4fac63dfa55`.
Candidate implementation `58858db0a04d61c5ad1d5fb9ca9e5a92276058d8`.
Apple M4 with 16 GiB RAM, macOS 27.2.1 (26B131) arm64, APFS,
Apple Clang 21.0.0, C++23, CMake 4.5.0 and Ninja.
Both full-engine builds were native Release with `-O3 -DNDEBUG`.
[Measured source hashes](SOURCE_SHA256SUMS)

## Observations

| Case | Baseline median | Optimized median |
| --- | ---: | ---: |
| Prepare eight point statements in one file transaction, 50,000 rows | 80.126 ms | 0.0494 ms |
| Commit the eight-statement transaction | 19.908 ms | 14.950 ms |
| Prepare one point statement on the same fixture | 16.17 µs | 12.10 µs |
| Commit one point statement on the same fixture | 14.961 ms | 14.024 ms |
| Reopen 50,000 ordered consolidated rows and 10,000 ordered delta rows | 6.881 ms | 1.859 ms |
| Reopen with the final two keys exchanged | 6.633 ms | 6.815 ms |
| Buffer pool hit at capacity 512 | 362.49 ns | 102.57 ns |
| Buffer pool hit at capacity 8 | 34.21 ns | 35.03 ns |
| Buffer pool hit at capacity 1 | 28.79 ns | 30.69 ns |
| Rejected pin with all 512 frames pinned | 423.76 ns | 50.29 ns |
| Clean eviction and read at capacity 256 | 16.46 µs | 16.16 µs |
| Dense 1-bit BIGINT block partial filter | 441.33 ns | 12.47 ns |
| Dense 64-bit BIGINT block validation | 3,320.98 ns | 392.90 ns |
| Dense 7-bit BIGINT block partial filter | 727.44 ns | 847.07 ns |

Whole-process peak RSS fell from 17.42 to 13.41 MiB in the point probe and
from 11.38 to 6.97 MiB in the ordered reopen probe. The late-disorder reopen
probe went from 11.34 to 11.39 MiB. Buffer pool peak RSS medians were both
3.78 MiB. The packed-codec process reached 1.64 MiB before and 1.67 MiB after.
The process observations include each fixture's setup and verification
boundaries. The narrow buffer controls and dense seven-bit partial filter
show measured costs alongside gains in other geometries. These are
bounded observations on one machine. [Timing summary](https://github.com/gipidevdor/GlifiStore/blob/b802ba5fecbdbd35bd77bfdcd02190633d0a4785/engineering/evidence/native-point-reopen-cache-codec-2026-11-30/performance-summary.json) · [Whole-process RSS](https://github.com/gipidevdor/GlifiStore/blob/b802ba5fecbdbd35bd77bfdcd02190633d0a4785/engineering/evidence/native-point-reopen-cache-codec-2026-11-30/process-rss.csv) · [Codec process RSS](https://github.com/gipidevdor/GlifiStore/blob/b802ba5fecbdbd35bd77bfdcd02190633d0a4785/engineering/evidence/native-point-reopen-cache-codec-2026-11-30/column-process-rss.csv)

## Reproduce the matched probes

Build the Engine and Storage libraries in Release at both recorded source
identities. Use the probe sources below with the same four libraries in
each revision. The indexed buffer probe also has the opt-in CMake target
`glifistore_buffer_index_benchmark`.

```sh
cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DBUILD_TESTING=OFF
cmake --build "$build" --parallel 5 --target glifistore_engine
/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -I"$source/include" "$probe_source" \
  "$build/libglifistore_engine.a" "$build/libglifistore_grammar.a" \
  "$build/libglifistore_storage.a" "$build/libglifistore_foundation.a" \
  -pthread -o "$probe"
```

Make the fixtures with the baseline binary in owned scratch. Repeat each case
for seven fresh-process pairs and alternate variant order.

- For point writes, create a seed with `seed FILE`. Copy it for every process.
  Run `batch-first FILE` or `single-first FILE` with alternating mode order.
  The first transaction of each kind is a warmup. Eight subsequent observations
  per mode time begin plus statements and durable commit separately. The
  process checks every value after reopen. [Point probe](point-batch.cpp) · [Point measurements](https://github.com/gipidevdor/GlifiStore/blob/b802ba5fecbdbd35bd77bfdcd02190633d0a4785/engineering/evidence/native-point-reopen-cache-codec-2026-11-30/point-observations.csv)
- For reopen, use `seed FILE ordered` and `seed FILE late-disorder`. Check every
  row using `verify FILE` outside the timed processes. Time `measure FILE 7`
  on each same fixture. The median is drawn from process medians. The OS page
  cache can retain data from previous opens. [Reopen probe](catalog_reopen_probe.cpp) · [Ordered](https://github.com/gipidevdor/GlifiStore/blob/b802ba5fecbdbd35bd77bfdcd02190633d0a4785/engineering/evidence/native-point-reopen-cache-codec-2026-11-30/reopen-ordered-observations.csv) · [Late disorder](https://github.com/gipidevdor/GlifiStore/blob/b802ba5fecbdbd35bd77bfdcd02190633d0a4785/engineering/evidence/native-point-reopen-cache-codec-2026-11-30/reopen-late-disorder-observations.csv)
- For buffer metadata, use `seed FILE` then `run FILE`. Each run checks the
  digest or exact error counts. The buffer result is the median of per-process
  mean operation times. [Buffer probe](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/benchmarks/buffer_index.cpp) · [Buffer measurements](https://github.com/gipidevdor/GlifiStore/blob/b802ba5fecbdbd35bd77bfdcd02190633d0a4785/engineering/evidence/native-point-reopen-cache-codec-2026-11-30/buffer-observations.csv)
- For the column microprobe, compile its source with the matching revision's
  `src/storage/column/bigint_column_block.cpp` and the same flags, with
  `-I"$source/include" -I"$source/src"`. Run with no arguments for five
  fresh-process pairs in alternating order. All 280 paired case digests
  match across revisions. Results report the median of per-process means.
  [Column probe](column_block_probe.cpp) · [Column measurements](https://github.com/gipidevdor/GlifiStore/blob/b802ba5fecbdbd35bd77bfdcd02190633d0a4785/engineering/evidence/native-point-reopen-cache-codec-2026-11-30/column-observations.csv)

Use `/usr/bin/time -l` for each timed process. The recorded point and reopen
results use process medians before computing the cross-process median.

## Verification and remaining scope

The exact-source native ASan/UBSan build passed all 52 CTest entries.
A separate TSan build passed six concurrency suites, the buffer pool check
and the corresponding mandatory formatting fixtures. The installed CMake
consumer and documentation policy passed. The new SQL point witness replays
a partial apply error with exact complete-encode equivalence, including an
eight-byte field across two pages. Other cases verify repeated edits,
ordinary fallback at the edit cap, disjoint generation shifts and rollback.
Indexed buffer metadata agrees with an independent linear oracle.

Eligible point commits preserve the existing v2 WAL sequence. General writes
and reopen still encode or decode the complete catalog. The buffer and
packed codec probes exercise independent components. SQL execution on
compressed segments and physical power-loss qualification remain open.

- [ASan/UBSan](asan-tests.log)
- [TSan concurrency](tsan-tests.log)
- [TSan buffer](tsan-buffer.log)
- [Fault and codec witnesses](witnesses.log)
- [Installed consumer](install-consumer.log)
- [Pinned formatting](format.log)
- [Documentation policy](documentation.log)
- [C++23 policy](cpp23-policy.log)
