# Darwin tagged BIGINT and root checksum kernels

The tagged BIGINT probe links the actual prior and candidate objects together.
It rotates their order in nine pairs per extent and byte alignment. Fixture
sizes range from one word to 524,288 words. Each observation checks every
decoded value. An exhaustive control for the selected short extents and
alignments checks every rejected tag position, the exact prefix and the
untouched suffix. No catalog load, file operation or worker dispatch happens
inside the interval.

Variant 0 is prior and variant 1 is candidate. The fixed four-cell kernel
uses two-register permutations and defers the final overlapping load until
the tags pass. The environment log records the compiler feature definitions.
The short calls have the same guarded extent and scalar tail operations.

The root probe compares the checksum and padding predicates on a 16 KiB
immutable image. The candidate verifies the reserved tail and advances the
prefix CRC over exactly that many zero bytes. The cases numbered 0 through
4 are a canonical root, corrupt prefix, corrupt first padding byte with a
matching CRC, corrupt final padding byte with a matching CRC, and corrupt
final padding byte with the original CRC. The independent portable seal
supplies the stored CRC. Each timed observation checks the exact admission
decision. The interval covers this predicate with a resident source. Public
file-open and durable publication are separate workloads.

## Reproduction

Set `SOURCE` to the final checkout containing the native kernel, `PROBES`
to this directory, and `WORK` to a new scratch directory. The environment
log identifies the parent. Recover the exact prior kernel with Git.

```sh
git -C "$SOURCE" show PARENT:src/platform/native_bigint_block.cpp > "$WORK/prior.cpp"
mkdir "$WORK/tagged" "$WORK/tagged-sanitized" "$WORK/root" "$WORK/root-portable"
sh "$PROBES/run.sh" "$WORK/prior.cpp" "$SOURCE" "$WORK/tagged" > "$WORK/tagged.csv"
sh "$PROBES/run-root.sh" "$SOURCE" "$WORK/root" > "$WORK/root.csv"
python3 "$PROBES/summarize.py" "$WORK/tagged.csv" "$WORK/tagged-summary.csv"
python3 "$PROBES/summarize.py" "$WORK/root.csv" "$WORK/root-summary.csv"
ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
    sh "$PROBES/run.sh" "$WORK/prior.cpp" "$SOURCE" "$WORK/tagged-sanitized" sanitize
sh "$PROBES/run-root.sh" "$SOURCE" "$WORK/root-portable" portable
```

The portable root control disables instruction selection for the CRC
translation units on the same Apple arm64 target and runs the same exact
predicate checks without timing many repeated invocations. The foundation
suite also checks the exact 16,320-byte suffix using independent reference
advancement from multiple raw remainders.
