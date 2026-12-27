# Native snapshot footprint verification

The local comparison used an Apple M4 with macOS 27.2.1 (26B131), Apple
Clang 21.0.0, SDK 27.2 and C++23. The detached baseline was
`95a3ac0f411a7e98f1c126982a23f8b9feb0c821`. The candidate added the shared
column definitions. Both used the same optimized probe and a one-participant
database option. File samples started from copies of the same seed.

The probe created two ROW tables with 10,000 BIGINT columns each. The
identifiers used the same `measurement_sensor_numeric_reading_` prefix and
decimal ordinals. Each table held one row with a key of 5, a last-column
value of 29 and NULLs elsewhere. Sixteen successive transactions pinned
generations while writes incremented a counter in a third table. The runner
sampled live process RSS using `ps -o rss=` at a barrier with all 16 pins held
and before allocating wide SELECT results. It alternated build order in seven
fresh-process pairs per mode. The [probe source](schema-rss-probe.cpp) links
with the Release engine, grammar, storage and foundation libraries. Invoke
`--seed PATH` once for file samples, then run `PATH 16` on a fresh copy or
`:memory: 16` for memory mode. At each `seeded` or `pinned` marker, sample the
live process and release it by sending a newline on standard input.

| Median resident bytes with the pins held | Baseline | Shared columns |
| --- | ---: | ---: |
| In-memory owner | 32,129,024 | 9,027,584 |
| File-backed owner | 34,832,384 | 8,224,768 |

Every process verified the counter and row counts at each pinned generation
and the full names, order and values at the oldest, newest and current
generations. File samples also verified an exact reopen, equal final main
file SHA-256 within each pair and an empty WAL. These observations describe
the wide pinned fixture and allocator on the recorded host.

For parallel WAL preparation, 64 frame slots previously required 1,049,600
bytes alongside the caller's frame. The replacement shares 256 bytes of
checksums and uses the caller's frame for encoding. The staging difference
is 1,049,344 bytes for a full window. In the native Release frame witness the
serial and parallel schedules agreed on persisted bytes, CRC32C, ordered
native events, partial-frame padding and reopened results at the tested
failure cuts. Through-footer time increased by 1.2%, 2.3% and 5.4% versus the
old preparation path at 256, 1,024 and 2,048 changed frames, respectively,
after normalization to each run's matched serial control. The complete probe
timings were comparable in the paired runs. The staging calculation excludes
the snapshots and the caller's frame.

The Release fault witness ran `build/glifistore_fault_tests --parallel-snapshot-pages`.
On the detached integration source, `scripts/dev.sh format` and
`scripts/dev.sh format-check` used clang-format 21.1.8.
`scripts/dev.sh verify` passed [64 ASan/UBSan tests](asan-ubsan.log) and the
[installed consumer](installed-consumer.log).
`scripts/dev.sh races` passed [11 ThreadSanitizer tests](tsan.log).
