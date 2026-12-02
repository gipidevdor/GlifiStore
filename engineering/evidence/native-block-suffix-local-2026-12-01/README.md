# Native filtered counts, catalog blocks and escaped SQL text

The control is the actual preceding working source over
`86fe0f316a6b3726fe29f76c21ce71899ea038f6`. The host was Apple M4 arm64,
macOS 27.2.1 (26B131), SDK 27.2 and Apple Clang 21.0.0. The native
paired probes use C++23 Release. The reproduction notes record exact
source revisions or reverse patches for each isolated control.
[Integrated source manifest](SOURCE_SHA256SUMS)
[Preceding pass](../native-filtered-reopen-local-2026-12-01/README.md)

| Workload | Preceding source | Candidate |
| --- | ---: | ---: |
| Filtered count on 99,997 native BIGINT rows, two columns, one participant | 375.82 µs | 32.78 µs |
| Same count, four participants | 100.34 µs | 13.12 µs |
| Filtered count with IS NOT NULL, 99,997 native BIGINT rows | 288.42 µs | 0.976 µs |
| Decode a keyed BIGINT catalog, 60,001 rows and eight columns | 8.114 ms | 2.819 ms |
| Decode a nullable BIGINT catalog, 60,001 rows | 3.297 ms | 1.842 ms |
| Parse a 64 KiB SQL literal with one early escape | 89.83 µs | 18.49 µs |
| Parse a 64 KiB SQL literal with escapes every 512 decoded bytes | 236.37 µs | 22.27 µs |
| Partial selection on 256 seven-bit BIGINT deltas, dense, unaligned | 107.44 ns | 44.29 ns |

The count probe uses eleven alternating process pairs and an independent
signed cardinality oracle. Width-three, nullable and 63-row fallback
controls stayed within 0.7% in paired ratios. The existing logical work
charge precedes the native scan, and aggregate work follows it.
[Count results](https://github.com/gipidevdor/GlifiStore/blob/ce72acc1d0994b3f7e55ce8a45ad0bd1972ee940/engineering/evidence/native-block-suffix-local-2026-12-01/execution/native-count-paired.csv)
[Reproduction](execution/reproduction.txt)

The catalog probe uses nine alternating pairs. All seven payloads match
byte for byte and all reopened cells and canonical round trips agree.
Small keyed and existing native storage controls stayed within 1% in
paired ratios. Median process peak RSS was 65,830,912 bytes on both
versions over seven pairs with source and reopened owners live. The
first-error witness checks both same-row orders of a duplicate key and
a malformed cell after a block boundary.
[Catalog results](https://github.com/gipidevdor/GlifiStore/blob/ce72acc1d0994b3f7e55ce8a45ad0bd1972ee940/engineering/evidence/native-block-suffix-local-2026-12-01/storage/value-delta-paired.csv)
[Peak RSS](https://github.com/gipidevdor/GlifiStore/blob/ce72acc1d0994b3f7e55ce8a45ad0bd1972ee940/engineering/evidence/native-block-suffix-local-2026-12-01/storage/value-delta-peak.csv)
[Reproduction](storage/reproduction.txt)

The parser probe uses thirteen alternating pairs. Ordinary, dense-escape
and short or late-escape controls stayed within 2% in paired ratios. The
scoped ASan/UBSan witness compares AST fields and full diagnostic triples
over 3,750 inputs.
[Parser results](https://github.com/gipidevdor/GlifiStore/blob/ce72acc1d0994b3f7e55ce8a45ad0bd1972ee940/engineering/evidence/native-block-suffix-local-2026-12-01/frontend/sparse-escape-paired.csv)
[Reproduction](frontend/reproduction.txt)

Thirteen alternating process pairs verify exact four-word masks using a
scalar signed oracle. Native seven-bit selection applies from 64 rows
on little-endian macOS arm64 with NEON. Dense, nullable and sparse
workloads at 64 or 256 rows improved in every pair. Dense five-row
fallback selection measured 28.61 to 29.75 ns. The 17-row dense fallback
was within 2%. Exact-extent, unaligned input and all sixteen tail lengths
are exercised in the native column block tests.
[Selection results](https://github.com/gipidevdor/GlifiStore/blob/ce72acc1d0994b3f7e55ce8a45ad0bd1972ee940/engineering/evidence/native-block-suffix-local-2026-12-01/platform/column-paired.csv)
[Reproduction](platform/reproduction.txt)

Integrated verification uses the accepted working sources.
[`scripts/dev.sh verify` tests](asan-ubsan.log)
[Installed consumer](installed-consumer.log)
[`scripts/dev.sh races` tests](tsan.log)
