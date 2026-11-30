# Apple Silicon hardware measurements

The follow-up extends the pending native hardware campaign on the same
Apple M4. Both accepted comparisons use Apple Clang 21.0.0, macOS SDK
27.2 and native Release C++23. Each candidate is paired with the original
route using identical input and the same exact-result oracle.
[Environment](environment.log) · [Selected source hashes](SOURCE_SHA256SUMS)

## Packed BIGINT range selection

The two- and four-bit range selection kernel reads compressed deltas
directly. A NEON table looks up the matching low and high nibble masks.
Lane rearrangement and shift-insert produce contiguous ordinal bits.
The checked caller intersects the result with validity. The scalar tail
reads the containing byte only at the two admitted widths.

| Dense input | Baseline median | Selected median |
| --- | ---: | ---: |
| 256 rows, 2-bit deltas | 881.26 ns | 12.95 ns |
| 256 rows, 4-bit deltas | 857.08 ns | 17.73 ns |
| 17 rows, 2-bit deltas | 79.02 ns | 21.91 ns |
| 17 rows, 4-bit deltas | 77.98 ns | 20.77 ns |

All dense cases in the table favored the selected route in 11 pairs.
With mostly NULL values, the 17-row four-bit control added 3.54 ns and
the 256-row control fell from 223.82 to 21.54 ns. Seven- and eight-bit
controls also ran. The scope is filtering a checked standalone column block.
[Paired observations](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-crc32c-local-2026-11-30/subbyte-selection-paired.csv) · [Reproduction](subbyte-selection-reproduction.txt) ·
[Assembly](subbyte-selection-assembly.txt)

## SQL tokenization

The lexer skips complete 16-byte whitespace groups through NEON when
admitted, then resumes at the first nonmatch with the existing byte
classification. Full tokenization includes token storage, lexical checks
and exact kind, byte-offset and spelling verification.

| SQL fixture | Baseline median | Selected median |
| --- | ---: | ---: |
| 64 projections with 16-space indentation | 5.331 µs | 4.283 µs |
| 64 projections with mixed space/tab indentation | 6.446 µs | 4.354 µs |
| Statement with a 4 KiB space run | 4.317 µs | 0.542 µs |

All three won every matched pair. The compact and point-statement controls
were near parity. [Paired observations](https://github.com/gipidevdor/GlifiStore/blob/6b60cf52dea28c5f0b128440863ba8fa62e6517a/engineering/evidence/native-crc32c-local-2026-11-30/lexer-whitespace-paired.csv) ·
[Reproduction and assembly](lexer-whitespace-reproduction.txt)

## Hardware selection controls

An explicit NEON allocation-bitmap count lost to Apple Clang's current
compiled loop in the 8 KiB pilot. Both long-key comparison candidates
improved synthetic shared prefixes and slowed the matched eight-byte key
lookup controls. The eight-byte cases exercise the fixed-width route.

The private Metal ordering shuffle improved single-tile GPU time, with
higher total latency. The atomic count candidate saved a dispatch and
50,176 bytes of private buffers. Same-process interleaving placed its
large-workload latency near parity, while its short nullable control
rose from 192.7 to 198.6 µs. Both candidates were discarded after exact
permutation and count checks under Metal API validation.

## Verification

The native suite passed all 59 tests with fatal ASan/UBSan and Metal API
validation. Scoped clang-tidy and the installed package passed. The
focused checks exercise both optimized and forced scalar execution,
including an exact-end column block, both vector sizes, the scalar tail,
exhaustive ASCII classification, and token-limit diagnostics.
[Native tests](hardware-native-sanitizers.log) · [Installed package](hardware-native-install.log) ·
[Analysis](hardware-analysis.log) · [Column checks](subbyte-selection-checks.log) ·
[Lexer checks](lexer-whitespace-checks.log)

Bounded fuzzing verified 10,000 SQL frontend inputs, 10,000 catalog inputs
and 2,293 snapshot inputs under ASan/UBSan. The snapshot run reached its time
limit. [Frontend](hardware-fuzz-sql_frontend.log) · [Catalog](hardware-fuzz-catalog_decoder.log) ·
[Snapshot](hardware-fuzz-snapshot_file.log) · [Commands](hardware-verification.txt)
