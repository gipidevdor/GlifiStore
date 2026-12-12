# Darwin open trace and latency

The trace probe counts calls on its own main file descriptor and checks the
sizes and offsets requested by each `pread`. It validates healthy and degraded
metadata peers, exact snapshot and page bytes, root generation, and equivalent
failure diagnostics for read errors and EOF on the second peer. The trace
checks requested operations without comparing physical storage traffic.

From an owned scratch directory, copy `build.sh`, `probe.cpp`, `trace.cpp`,
`trace.hpp` and `run.py`. Run the following against the same source interface
and matched Release archives.

```sh
zsh build.sh SOURCE PRIOR_ARCHIVES CANDIDATE_ARCHIVES
python3 run.py OUT FIXTURE_DIRECTORY
```

The timing binaries omit interposition. Each process times checked warm open
on its own fixture, and verifies payloads outside the timed interval. The
driver alternates seven paired processes per owner. The snapshot shape has
60,001 logical payload bytes. The pager shape has one retained data page.
