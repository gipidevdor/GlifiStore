# Darwin scheduling comparison

This opt-in C++23 experiment compares the existing bounded worker pool, a private
Dispatch adapter and direct sequential execution. It measures scheduling around
the same deterministic chunk work. It does not replace the production executor,
change SQL scheduling, admit parallel WAL ownership or establish a database-wide
performance advantage. The [prior model](../spec/models/darwin-scheduling.md)
defines resource, callback, completion and comparison obligations.

## Build and run

Use a native Mac and reuse the normal build tree. Enable experiments and select
an optimized, uninstrumented build for performance observations:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DGLIFISTORE_BENCHMARKS=ON -DGLIFISTORE_SANITIZERS=OFF \
  -DGLIFISTORE_THREAD_SANITIZER=OFF -DGLIFISTORE_COVERAGE=OFF \
  -DGLIFISTORE_FUZZING=OFF
cmake --build build --target glifistore_darwin_scheduling_benchmark --parallel 3
build/glifistore_darwin_scheduling_benchmark --self-test
build/glifistore_darwin_scheduling_benchmark --workers 4 --samples 7
```

Workers are bounded to 1 through 16. The optional sample count must be odd,
1 through 9; default values are four workers and seven samples. Invalid,
unknown, repeated or overflowing arguments fail before measurements.

The native adapter uses the C function form of Dispatch from libSystem. Its SDK
headers stay private to `src/platform/`; callers and the experiment remain C++23.
The experiment creates no files. Redirect measurements only to a deliberately
owned result path, and retain accepted campaigns under the repository's global
two-campaign policy.

## Work and scheduling populations

Every chunk reduces a contiguous integer range using `v*v + 3*v + salt`, with
input values cycling through 1 to 251. A closed-form periodic sum checks every
output after every invocation. The same callback, input, chunk geometry and salt
are used in all three modes. Output reset, exact verification and CSV emission
remain outside timing. A mismatch or API failure rejects the affected workload.

| Shape | Chunks | Values per chunk | Input values |
| --- | ---: | ---: | ---: |
| Single | 1 | 1 | 1 |
| Tiny | 64 | 1 | 64 |
| Small | 64 | 64 | 4,096 |
| Medium | 64 | 4,096 | 262,144 |
| Large | 128 | 4,096 | 524,288 |

The largest input is 4 MiB, plus 1 KiB of chunk output. These are payload sizes,
not a process-memory cap: allocator overhead, worker stacks and system runtime
state remain additional. The workload measures a warm integer scan/reduction;
it does not reproduce SQL parsing, result construction, random I/O or commit.

The pool retains its production synchronous borrowing, worker channels and
single-batch admission. The Dispatch adapter completes index zero on the caller,
then runs up to the configured worker budget as dynamic work loops through
`dispatch_apply_f` with automatic queue selection. This preserves caller
participation but delays Dispatch until the first chunk finishes. Dispatch decides
actual thread placement and parallelism; a configured lane cap is not a measured
thread count. Worker limit one and one-item batches use only the caller. Empty
adapter batches execute no callback.

The private adapter has independent stack state for each call. It does not add
the pool's shared-owner busy gate or dedicated worker lifetime. Callback exceptions
are caught before returning through the C API; after all callbacks finish,
allocation failures map to `limit` and other exceptions map to `execution`.
Cancellation does not roll back output already written. These differences are why
the measured adapter is not automatically selected as the production backend.

## Records and interpretation

CSV format version 1 starts with separate setup records for pool construction
and the first 64-chunk adapter call. The latter includes actual work and any
runtime setup; it is not a queue-construction measurement or a proof of a cold
operating-system runtime. Do not compare those two setup records as equivalent
operations.

Each workload warms and verifies all three modes once before recording samples.
Six fixed permutations rotate execution order across samples. Each sample record
contains the shape, configured worker budget, chunk dimensions, backend, sample
number, position, elapsed steady-clock nanoseconds, mode median and verification
status. A sequential record reports the experiment's configured worker budget
for context, but executes only on the caller.

The `performance_build` column requires optimization and no detected sanitizer.
It is a conservative build indicator, not a complete flag/source audit. Retain
compiler flags, source identity, SDK, OS, CPU, competing work and thermal/power
conditions with accepted measurements. Instrumented runs verify behavior only.
Seven samples provide descriptive medians, not p99, uncertainty, energy use or
steady-state throughput. Repeated wins over a reviewed workload range are needed
before selecting a production scheduler or a crossover threshold.

[Apple's Dispatch API](https://developer.apple.com/documentation/dispatch/dispatch_apply)
waits for all iterations before returning. Its [concurrency guide](https://developer.apple.com/library/archive/documentation/General/Conceptual/ConcurrencyProgrammingGuide/OperationQueues/OperationQueues.html)
explains why scheduling overhead can dominate short independent tasks. Use the
sequential control and increasing chunk work to identify that cost on the tested
Mac. Neither Dispatch nor a custom worker pool removes commit serialization.
