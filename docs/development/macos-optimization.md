# macOS optimization

GlifiStore is Apple-only, with native macOS as the currently admitted OS under
[ADR 0029](../adr/0029-apple-only-product.md). Keep native instructions and SDK
types under `src/platform/`. Bind SQL semantics,
row visibility, the statement work budget, and error ordering in portable code.
Use one catalog and file codec contract across admitted Apple builds. Native APIs
are selected by complete-workload measurements, with exact result and recovery
checks; their existence alone is not a reason to change a default.

| Placement | Optimization and admission |
| --- | --- |
| Lexer and parser | NEON scans quoted bytes. The parser compares borrowed keyword and symbol spellings with an ASCII fold and copies quote-free interiors as a single string. Scan lengths, escapes, token offsets and diagnostics remain explicit. |
| Simple SQL scans and aggregates | Bind fixed column and operator choices outside hot loops. Ordinary SELECT with a supported BIGINT leaf charges the predicate per visited row and uses the bound column directly. Global `COUNT(*)` reduces matches, and complete `COUNT(column)` reduces NULL tags. Compound predicates retain ordered evaluation. |
| Column layout, arithmetic and projections | Checked seven-bit BIGINT blocks compare eight packed deltas in one unsigned word. On macOS ARM64, partial ranges over byte-aligned deltas use fixed-width ordinal masks. Complete vectors use NEON, and the one-byte path also admits short blocks. Tagged `Value` cells require safe alternative access or packing. Check integer overflow and NULLs and establish floating-point order before replacing a numeric reduction. |
| Grouping and `ORDER BY` | Measure typed ordinals, radix, and bounded sorting before moving result rows. Keep key direction, NULL placement, ties, comparator work and result window in the SQL model. The Metal ordering experiment isolates the ordinal stage. |
| Catalog and transactions | Profile fixed-width encoding, allocation and snapshot copy costs separately from file synchronization. Integrate new typed batches under the common catalog and visibility rules. Compare aggregate memory traffic as well as per-row compute. |
| Snapshot, WAL, pager and index pages | The pager validates checked page pins and uses the CRC32C adapter for wire checksums. NEON handles eligible zero padding and nullable tag spans. Index routing and fixed-width comparisons preserve the key order of the ordinary path. Measure page residency independently from lookup arithmetic. |
| Native file and buffer management | WAL apply borrows checked adjacent images from its ordinary four-frame read window or the admitted large staged window and groups their positional writes. The ordinary fallback preserves the first checked failure and the written prefix when window reads fail. Measure APFS transfer, file synchronization and lock waits separately. |
| Worker and publication paths | Measure queue, ownership and scheduling overhead per batch, alongside actual query latency. Preserve resource bounds, lifetime and publication ordering. |
| Metal compute | Use the opt-in filter, ordering and fused-count experiments for GPU placement. Evaluate reusable typed inputs, expensive independent work and compact outputs. Include packing, command encoding, wait and readback in the comparison. |

An eligible correlated equality scan can compare packed BIGINT rows with NEON.
It converts batches of eight comparisons into ordered bits and handles a short
tail with scalar comparisons. The SQL caller consumes matching ordinals in
encounter order and charges inspected rows through the last required result.
The ordered lookup and ordinary predicate routes remain available for other
admitted shapes and targets. [LATERAL query model](../spec/models/sql-lateral.md)

## V3 work reuse and transfer costs

The file-backed SELECT path can reuse checked table metadata for the same file,
registered epoch and table. Exact admitted SQL bytes can reuse parsed shape
data. Each call checks its binding and budgets and builds an independent
result. Narrow eligible BIGINT reads decode the selected fields after checking
the record, and eligible inline TEXT scans compare borrowed bytes. Overflow
TEXT cases use their checked owning decoder.
[Paged table reads](../spec/models/v3-paged-table-read.md) ·
[Row values](../spec/models/v3-row-values.md)

The native directory reader validates the CRC32C envelope once and
qualifies the complete body in the owning frame. A narrow dense primary-key
window can seek to its first locator and reuse the checked ancestor path
through the remaining selected entries. An acknowledged canonical extent
also supports terminal counts without directory reads when the ordinary
allowances fit. A completed eligible range scan after reopen can retain
the corresponding read and coordinate witness for later intervals.
Positional BIGINT input and eligible consolidation stream native or checked
encoded cells through the common private paged frame codec. These paths
avoid repeated allocation, decoding and traversal before considering
additional parallel work. [Dense native windows](../spec/models/v3-paged-ordered-and-aggregate-select.md) ·
[Private SQL rows](../spec/models/v3-private-sql-rows.md).

On the staged 4,097-frame control, the no-retry WAL apply path issues 1,025 data
transfers for contiguous destinations. Read, validation, WAL synchronization
and anchor publication retain their own costs. The native campaign separates
this control from public SQL commit, opt-in consolidation and identical-file
reopen. [Transfer contract](../spec/models/v3-bulk-commit-transfer.md) ·
[Native measurements](../../engineering/evidence/native-v3-wal-apply-2026-12-15/README.md)

## Branchless execution and prediction

The CPU predicts the direction of conditional branches to keep its pipeline
busy. SQL selectivity and NULL patterns vary by data, so per-row hints would
encode a distribution the engine cannot assume. Hoist the mode, bindings and
fixed checks when the query shape supplies that information. A branchless
comparison expresses per-item selection or accumulation as data. On Apple
silicon this can compile to `csel`, masks or NEON compares, while the loop
still has a control branch. Inspect the generated code and measure sparse,
dense and irregular input before choosing a default. Retain measured latency
separately from branch-misprediction evidence. Use the Instruments
CPU Counters instrument to attribute hardware stalls when the host exposes
the counters. Profile-guided optimization is a separate build experiment that
needs representative training data and independent validation workloads.
[Apple CPU bottleneck guide](https://developer.apple.com/documentation/xcode/addressing-cpu-bottlenecks)
[Clang profile-guided optimization](https://clang.llvm.org/docs/UsersManual.html#profile-guided-optimization)

Apple silicon exposes further ISA capabilities such as SME on selected chips.
Admission alone supplies no benefit for the current operator mix. A matrix
extension belongs behind a typed numeric kernel and an exact operations
contract when a measured workload needs it. [Apple silicon CPU guide](https://developer.apple.com/documentation/apple-silicon/cpu-optimization-guide)

## Metal placement

Single-row operations, one-pass predicates at current table sizes, lexer scans
and serialized WAL work fit the CPU and VFS. Candidate GPU inputs are pinned,
read-only, typed batches from immutable snapshots. Reusing a batch across
operators can amortize preparation and one completion wait. The fused count
experiment evaluates multiple independent conjunctions over two typed BIGINT
columns and reads back one count per threshold pair. Ordering has a measurable
GPU kernel but must also beat a typed CPU implementation with the same order
and compatible SQL work accounting. A GPU result can reach SQL only after
the owning snapshot, error, fallback and resource-lifetime contracts are
verified. [Apple unified-memory guidance](https://developer.apple.com/videos/play/tech-talks/10580/) ·
[Apple CPU and GPU synchronization](https://developer.apple.com/documentation/metal/synchronizing-cpu-and-gpu-work)

## Bounded measurements

The quote benchmark compares complete tokenizer calls on checked fixtures. It
alternates reference and selected order, warms each path, and checks the kinds,
offsets, and source text against an expected token sequence. Short literals,
long runs, and doubled delimiters expose crossover and escape costs. Record the
actual compiled backend separately from measured latency.

The Metal benchmark uses deterministic packed inputs up to 100,000 rows. It
checks every warm selection mask against a scalar mask, requires successful
GPU dispatch and records setup separately. Warm latency includes copying,
submission, waiting and copying the result. The comparison deliberately starts
after packing and excludes the construction of SQL results. Reusable staging
buffers are bounded by the experiment's maximum capacity. The Metal library is
built only when explicitly enabled and its shader is compiled at runtime from
built-in source. The BIGINT buffers use Metal Shading Language 2.3, available
from macOS 11. [Apple Metal compute guide](https://developer.apple.com/documentation/metal/performing-calculations-on-a-gpu)

The local Apple M4 campaign includes the workloads, raw measurements and
correctness checks. [Native result record](../../engineering/evidence/macos-kernels-local-2026-11-29/README.md)

The branchless follow-up includes the parser, filtered COUNT, storage and
Metal ordering comparisons, with assembly witnesses and CPU controls.
[Branchless and Metal ordering results](../../engineering/evidence/macos-branchless-local-2026-11-29/README.md)

The fused-count benchmark separates context setup, packing tagged values,
preparing typed input, building a CPU index, and warm count batches. Compare
CPU tagged and typed scans, a compacted CPU scan, the prepared CPU index and
Metal on the same predicates. Each reported result is checked against the exact
CPU count. The operation preserves the order of threshold pairs, and the largest
batch returns 512 bytes of counts. Separate first-use costs from costs for reusing
the prepared data. [Fused count model](../spec/models/metal-bigint-count.md)

On Apple M4, a warm Metal context benefits a few large 128-pair batches before
CPU index construction amortizes. Small batches, fresh contexts and a prebuilt
CPU index favored the CPU in the measured cases. [Fused count results](../../engineering/evidence/metal-fused-count-local-2026-11-30/README.md)

The follow-up measures bound BIGINT filtering on paginated SELECT, grouped
seven-bit partial ranges in the standalone codec, and a four-threshold Metal
mode. The Metal mode reuses each row's loads across four threshold pairs. At
100,000 rows it reduced warm GPU latency for 32- and 128-pair batches in both
measured distributions. Context opening and indexed CPU reuse still determine
placement. The mode is explicit in the private experiment.
[BIGINT follow-up](../../engineering/evidence/bigint-select-packed-metal-local-2026-11-30/README.md)

The v3 ordered WAL checksum uses native CRC32C on the admitted Apple arm64
builds. The private accumulator feeds the exact header and frame bytes without
copying them. On Apple M4 the selected route took about one twentieth of the
portable route's checksum time over the tested record streams. The result
covers checksum computation. With that change and one fewer full WAL scan,
the measured v3 open with 1,024 frames fell from 114.1 to 47.6 ms.
[Ordered checksum and publication measurements](../../engineering/evidence/native-code-quality-local-2026-11-30/README.md)

For complete groups of 1,024 or 256 bytes, the Apple arm64 checksum adapter
now issues four independent chains of `CRC32CX` and combines their remainders
with `PMULL`. Narrow CRC instructions consume the final bytes and the logical
zeroes in checked checksum fields. The comparison uses the previous serial
hardware kernel and reports checksum time separately from storage synchronization.
[Native CRC32C measurements](../../engineering/evidence/native-crc32c-local-2026-11-30/README.md)

The November 30 Apple M4 comparison includes NEON packed ranges, conditional index
routing, record-page padding, branchless doubled-quote decoding and wide
`ORDER BY` binding. The Metal probe shows when jointly valid compaction and
single-tile completion repay their setup costs. Use the reported preparation,
warm and first-call results for placement and the instruction witnesses for
claims about conditional selection. [Native NEON, branchless and Metal results](../../engineering/evidence/macos-neon-branchless-local-2026-11-30/README.md)

Automatic placement in the prepared Metal count experiment uses the existing
shared bytes for one CPU threshold pair. The GPU comparison mode keeps its
dispatches. On Apple M4, this reduced preparation plus the first grouped call
from 323 to 79 µs for the 100,000-row, 25%-valid fixture with an open context.
The short one-byte filter and single-pass v3 frame assembly also have exact
paired measurements. [Native review iteration](../../engineering/evidence/native-review-iteration-local-2026-11-30/README.md)

The experimental Metal ordering context can complete an already ordered batch
with the identity permutation after validating every key. Its GPU-only mode
preserves the comparison route. On Apple M4 the 100,000-row ordered fixture
fell from 2.68 to 0.195 ms. `Decimal` comparison also uses an exact integer
path in scalar and mixed-scale cases. [Follow-up measurements](../../engineering/evidence/native-review-followup-local-2026-11-30/README.md)

Dense BIGINT blocks write fixed-width little-endian lanes and reduce
canonical bounds once per block. Apple Clang emits NEON reductions for the
8-, 16- and 32-bit lanes. The paired measurements cover block encoding and
validation, including short and nullable controls. The same campaign measures
direct caller-only executor dispatch and four-frame WAL reads. WAL validation
is timed separately from durable replay. [Native code audit cycle](../../engineering/evidence/native-audit-cycle-local-2026-11-30/README.md)

The SQL lexer scans admitted 16-byte whitespace groups with NEON before
classifying the next byte. Packed two- and four-bit BIGINT ranges use NEON
nibble lookup and fixed-width scalar tails. Measurements cover complete
tokenization, exact ordinal masks, and control workloads. The same hardware
review checks pager bit counts, fixed-width index keys and both GPU and
end-to-end Metal latency. [Paired hardware measurements](../../engineering/evidence/native-crc32c-local-2026-11-30/hardware-expansion.md)

Three-, five- and six-bit BIGINT ranges use fixed NEON table and shift
patterns to reconstruct sixteen lanes from exact six-, ten- or twelve-byte
groups. Darwin v3 inspection reads up to four contiguous frames per
`pread`. Measurements distinguish fewer transfers, late validation and
durable replay with native file synchronization. [Darwin review and timings](../../engineering/evidence/native-darwin-audit-local-2026-11-30/README.md)

Build the experiments on a native Mac.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_EXPERIMENTAL_METAL=ON
cmake --build build --target glifistore_sql_quote_benchmark \
  glifistore_sql_parse_benchmark glifistore_select_rss_benchmark \
  glifistore_storage_byte_checks_benchmark glifistore_metal_bigint_benchmark \
  glifistore_column_delta_selection_benchmark \
  glifistore_metal_bigint_order_benchmark glifistore_metal_bigint_count_benchmark \
  glifistore_metal_bigint_filter_tests glifistore_metal_bigint_order_tests \
  glifistore_metal_bigint_count_tests
ctest --test-dir build -R '^metal_bigint_(filter|order|count)$' --output-on-failure
build/glifistore_sql_quote_benchmark
build/glifistore_sql_parse_benchmark long_text
build/glifistore_select_rss_benchmark count_bigint_mixed
build/glifistore_select_rss_benchmark page_bigint_mixed
build/glifistore_select_rss_benchmark page_bigint_null
build/glifistore_storage_byte_checks_benchmark "${TMPDIR:-/tmp}"
build/glifistore_column_delta_selection_benchmark
build/glifistore_metal_bigint_benchmark
build/glifistore_metal_bigint_order_benchmark
build/glifistore_metal_bigint_count_benchmark
build/glifistore_metal_bigint_count_benchmark --compare-tiling
build/glifistore_metal_bigint_count_benchmark --compare-tiling=grouped-first
```
