# Native full-file synchronization calls

The probe links the unchanged Release static archives from GlifiStore
`5c23115931bee0b995cea1f1f4d99c6ce8c71dea` on macOS arm64. Use
`run-fullsync-probe.sh SOURCE RELEASE_BUILD EMPTY_SCRATCH` with that source
and its Release build. The JSON Lines output covers two transactions in
fresh databases. Each transaction updates or deletes one primary key
from an independently seeded table with 100,000 rows. The probe verifies
every surviving value after commit and again after close and reopen.

The executable provides the `fcntl` symbol to its linked static objects.
`nm -g fullsync-probe` showed `T _fcntl`. The two direct product call sites
are in `src/platform/darwin_file.hpp`. The wrapper resolves libc's function
with `dlsym(RTLD_NEXT, "fcntl")`, forwards `F_SETFL` with its integer
argument and forwards every `F_FULLFSYNC` request unchanged. The successful
reopen exercises the existing-descriptor `F_SETFL` path. Unexpected
commands abort the probe. `F_GETPATH` and `fstat` collect the descriptor
role and file extent before the real call. The wrapper restores errno
after logging.

Capture starts after the SQL mutation is prepared and ends when
`Transaction::commit` returns. Both transactions requested four full
synchronizations and all four returned success, without an interrupted
attempt. The observed sequence was the armed WAL, main file twice, then
the truncated WAL. The two main-file syncs correspond to the two root
slots in `src/storage/snapshot_file.cpp`. The WAL extents before the
first sync represent one frame for the update and 110 frames for the
delete on this fixture. Those are logical file extents. The trace measures
the count and sequence of requests to the native API. The latency
comparison uses separate uninstrumented executables.

The existing [ADR 0017](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/adr/0017-v2-main-sync-coalescing.md)
specifies the durability barriers. The second root update follows a
successful synchronization of the first root and the changed pages.
Retirement follows a successful synchronization of the peer root.
