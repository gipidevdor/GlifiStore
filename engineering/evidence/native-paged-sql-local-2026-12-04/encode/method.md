# Direct ordinary catalog emission

The control compares the original indexed encoder from revision `beed6ee`
with the same native Release engine and a replacement catalog codec object.
Both binaries link their selected codec object in the same position, before
the same static archives. Database publication, storage, types and other
dependencies come from the original build.
[Exact build invocations](build-argv.json)

The memory fixture contains one delta-only table. The keyed TEXT cases have
1,000 or 100,000 rows, sequential BIGINT keys and a 4-byte TEXT seed. The first
key carries one 43-byte replacement. The 100,000-row native BIGINT case
has two fixed-width unkeyed columns and exercises the block writer. Each
case derives the extent from count-only validation and checks every typed
decoded value against the independent fixture rule. Each timed indexed
encoding must equal the growing encoder's bytes exactly. The runner
also checks the byte count and CRC across the two executables.

The clock covers the complete indexed encoder, including allocation,
checked traversal and key witness refresh. Fixture creation, exact byte
comparison and destruction are outside the clock. Each fresh process
produces thirteen observations and reports the median. There are nine
serial before/after process pairs per fixture with alternating order.
Darwin peak RSS includes fixture construction and exact verification.

Compile the probe against the original native Release build with the
compiler and link flags recorded in the invocation manifest. Use the
original and candidate codec objects as indicated, producing `before`
and `after` in the same private directory. Then run the paired observer.

```sh
python3 run-encode.py "$WORK"
```

This experiment measures the codec phase. The durable SQL point workload
separately measures statement preparation, commit through WAL retirement,
and exact values after file reopen.
