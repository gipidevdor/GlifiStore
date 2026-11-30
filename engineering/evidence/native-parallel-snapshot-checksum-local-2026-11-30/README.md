# Native snapshot CRC32C equivalence

## Checked behavior

The opt-in full snapshot path computes CRC32C on contiguous logical byte ranges
and combines their checksums exactly in byte order. Page discovery and checksum
work share the database's bounded executor when both qualify. The
[operational model](../../../docs/spec/models/parallel-snapshot-checksum.md)
specifies the composition identity and commit refinement.

The native witness compares the portable reference CRC32C of the encoded
payload with the persisted 32-bit value in both roots and the WAL target.
It compares serial and opt-in main and WAL files byte for byte and checks the
ordered native events. Cases cover the first commit with no shared pages,
uneven binary text, nonzero and zero-padded shrink, growth and three interrupted
commit traces. Reopen verifies the complete old or new snapshot. The admission
probe covers one participant, one byte below the threshold, the exact threshold
and an occupied executor batch. A separate public option check rejects a zero
threshold.

## Reproduction

Native macOS 27.2.1 (26B131), Apple M4 arm64, Apple Clang 21.0.0
(`clang-2100.4.1.1`), SDK 27.2, C++23 and clang-format 21.1.8.

```sh
task_scratch=$(mktemp -d "${TMPDIR%/}/glifistore-crc-checks.XXXXXXXX")
trap 'rmdir "$task_scratch"' EXIT
export GLIFISTORE_TEST_DIRECTORY="$task_scratch"
scripts/dev.sh format
scripts/dev.sh format-check
scripts/dev.sh verify
scripts/dev.sh races
cmake -P scripts/check-documentation.cmake
```

## Results

- 49 ASan/UBSan tests passed, including the full v2 fault campaign and the
  dedicated `parallel_snapshot_pages` witness. The installed consumer passed.
  [Suite](asan-ubsan.log) [Installed consumer](installed-consumer.log)
- All nine tests in the TSan profile passed, including the same checksum,
  byte equality and fallback witness. [Suite](tsan.log)

This evidence addresses exact equivalence and local race detection. Workload
crossover and platform-wide activation remain open.
