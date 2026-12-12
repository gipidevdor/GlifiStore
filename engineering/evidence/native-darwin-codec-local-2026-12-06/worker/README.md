# Worker handoff measurements

The [retained worker probe](../../native-domain-ownership-local-2026-12-06/probes/worker_dispatch_probe.cpp)
uses the same immutable output shape and checks every indexed value. The
[driver](../../native-domain-ownership-local-2026-12-06/probes/run_worker_dispatch.py)
alternates nine fresh-process pairs per shape and takes the median of eleven
batches of repeated executions after executor setup.

Compile the probe with `/usr/bin/clang++ -std=c++23 -O3 -DNDEBUG`, the shared
`include` and `src` directories, and the parent verification build's
`libglifistore_foundation.a`. Compile the candidate using the same probe and
flags with `src/concurrency/parallel_executor.cpp` from the frozen source.
Run the driver with the two binaries and `--pairs 9` in an empty scratch
directory. This isolates executor work from catalog decoding and I/O.
