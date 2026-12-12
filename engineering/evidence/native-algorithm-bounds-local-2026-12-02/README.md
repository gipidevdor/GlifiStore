# Native algorithmic bounds review

The control is commit `8313d2e3eea3cd78dfa2559aefedeeca3f20eb91` plus the
[pre-review source patch](control-source.patch). The patch includes the
uncommitted source already tested in the [preceding campaign](../native-bounded-design-local-2026-12-02/README.md).
The [control hashes](CONTROL_SHA256SUMS) identify those affected files.
The [candidate hashes](SOURCE_SHA256SUMS) identify the native sources
modified in this review and the retained preceding changes.

- [Generic SQL key validation](dml/README.md) shares immutable keys
  with the catalog checker. A strictly increasing prefix uses constant
  membership storage. Disorder uses bounded probing and a balanced
  fallback with a worst-case logarithmic number of comparisons per key.
- [Independent pager](pager/README.md) finds the lowest free ID using
  two summary words and at most one group of 64 bitmap bytes. Preparation
  uses the canonical slot and a single staged byte change. Native timing
  distinguishes selection and preparation from synchronized operations.
- [Buffer pool](buffer/README.md) checks an exact page ID in the dense
  directory or in the bounded compressed trie. Eviction still observes
  the indexed least-recently-used candidate and original I/O order.
- [V3 cache](v3-cache/README.md) checks complete page references in
  logarithmic time for indexed capacities and removes reused addresses
  through the same ordered index. Outstanding pins retain their bytes.
- [Private V3 allocator](../../../docs/spec/models/v3-allocation-leaves.md)
  reconciles ordered ledgers and exact drain witnesses with bounded
  forward cursors. The test verifies the continuing validation of
  witnesses after the release budget is exhausted.
- [C++23 source policy](policy/README.md) pairs return-type angles in
  one lexical pass and tracks declaration attributes in the next.
  The candidate matching work is linear in tokens, with extra storage
  proportional to the recognized candidates.

## Complexity and safety review

| Boundary and source | Input dimensions and checked behavior |
| --- | --- |
| [Native CLI](../../../cli/main.cpp), [lexer](../../../src/lexer/lexer.cpp) and [parser](../../../src/parser/parser.cpp) | CLI line storage caps input at 1 MiB and discards an excess physical line through its delimiter. Lexical traversal advances through input bytes with a separate token cap. Pratt binding retains expression height and checks depth and node counts without revisiting subtrees for that check. |
| [Scalars](../../../src/types/scalars.cpp) and [time-zone loading](../../../src/platform/named_zone.cpp) | Scalar parsing consumes the provided representation, with checked signed/decimal bounds. The named-zone file and offset candidates use finite limits; offset membership is ordered. Arithmetic and normalization remain exact. |
| [SQL execution](../../../src/execution/executor.cpp) | Rows, cells, result bytes and charged execution work have separate ceilings. Shared schema lookup bounds wide name resolution. Large ORDER BY name binding sorts projected names once and resolves each key by binary search. The ordinary row sort still uses `O(R log R)` comparator calls, each with a separate key count and text cost, to preserve ties and budget outcomes. GROUP BY uses ordered membership with charged TEXT comparisons. |
| [Catalog codec](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/src/catalog/catalog_codec.cpp) and [generations](../../../src/core/delta_rows.hpp) | Extent, schema, cells and payload are checked separately. The ordered key prefix uses constant scratch, and bounded probing defers to deterministic comparisons. Published schema and row data retain their owners. Mutation copies touched blocks or metadata sections. |
| [Page access](../../../src/storage/paged/rows.cpp), [indexes](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/src/storage/index/tree_lookup.cpp) and [file owner](../../../src/storage/paged/file.cpp) | Page readers validate the admitted geometry before direct entry access. Typed and directory lookups use ordered keys and checked depth. The v3 cache finds a resident reference logarithmically in indexed mode. Full-cache misses still inspect up to the configured resident count under concurrent pin releases. Allocation and physical synchronization have separate costs. |
| [Recovery](../../../src/storage/paged/replay.cpp), [snapshot storage](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/src/storage/snapshot_file.cpp) and [native file adapter](../../../src/platform/darwin_file.hpp) | WAL inspection covers admitted frames in wire order and validates bytes before replay. CRC and padding checks traverse the admitted bytes. Native transfer offsets and lengths are checked before system calls. EINTR retries and native I/O latency depend on the platform and are outside a CPU bound in bytes. |
| [Worker executor](../../../src/concurrency/parallel_executor.cpp), [publication](../../../include/glifistore/concurrency/immutable_publication.hpp) and [SPSC queue](../../../include/glifistore/concurrency/spsc_queue.hpp) | Participant and item admission precede dispatch. Prepared publication and hazard collection preserve the ownership epochs and reclamation order. Queue operations use constant steps under their single-endpoint ownership contract. A retained pin or application callback has its own lifetime contract. |
| [Platform kernels](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/src/platform/snapshot_checksum.cpp) and [Metal ordering experiment](../../../src/platform/metal_bigint_order.mm) | CPU byte kernels consume each admitted chunk and handle tails. Metal ordering uses a bounded bitonic network with `O(R log² R)` compare-exchange work and exact ordering witnesses. The optional experiment has separate admission and is outside ordinary SQL dispatch. |
| [Grammar compiler](../../../tools/grammar_compiler/main.cpp), [official grammar reader](../../../tools/sql_grammar_audit/main.cpp), [assurance](../../../tools/assurance/main.cpp) and [build checks](../../../scripts/verify.cmake) | Grammar source, parser depth, XML geometry and FIRST/FOLLOW fact storage have independent guards. XML declarations are inert. Actual assurance stream bytes are admitted before accumulation. Build checks bound subprocesses and scope their inputs to checked paths. |

Generic INSERT retains individually validated TEXT in its private staging
before the final aggregate snapshot extent check. The expression and cell
limits imply a finite bound. A tighter aggregate staging cap requires a
borrow-first path that preserves the precedence of later expression, column
and duplicate failures. Generic ORDER BY requires a separate equivalence
case for changing its comparison schedule and logical charges. The table
records reviewed paths and bounds, with additional proof, workload and
platform qualification still open.

## Reproduction and profiles

Apply the pre-review source patch to a clean control worktree at the stated
revision. Check its native source files with
`shasum -a 256 -c CONTROL_SHA256SUMS` from that worktree, using the absolute
manifest path. The probe records document each Release build and exact oracle.
The integrated profiles are `scripts/dev.sh verify` and `scripts/dev.sh races`
under native macOS with the pinned formatter and the test reference library.
[ASan and UBSan](verify-tests.log) ·
[installed C++ consumer](verify-consumer.log) ·
[TSan](races-tests.log) · [toolchain and host](environment.log)
