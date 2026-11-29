# GlifiStore relational snapshot format v1

This is the historical v1 contract and evidence scope. The active writer uses
[container v2](storage-v2.md). Recognizable v1 files return `unsupported` unchanged;
there is no implicit conversion. The remainder describes the previous backend.

This specification defines the **experimental** storage implementation in
`src/storage/snapshot_file.cpp`. A filename convention is `database.gsdb`, with
`database.gsdb.wal` alongside it. It is incompatible with the previous GlifiStore
key/value format. The engine is an architectural prototype; no crash campaign,
physical power-loss qualification, production readiness, or complete ACID
certification is implied by the code or unit tests.

This is a bounded whole-catalog snapshot foundation. It does not implement the
target page allocator, buffer pool, B+Tree, compressed column segments, incremental
WAL, checkpoint reclamation, or final HTAP file layout. The application-level
catalog payload has its own versioned codec.

## Integer and checksum conventions

All integer fields are unsigned little-endian, independent of C++ object layout.
Checksums are CRC32C/Castagnoli, reflected polynomial `0x82f63b78`, initial state
`0xffffffff`, final XOR `0xffffffff`. The check vector `123456789` is `0xe3069283`.
The checksum field itself is zero while calculating a header or footer checksum.
All reserved bytes must be zero.

Payloads are at most 64 MiB. Main files are at most 1 GiB. Offset, extent and
generation arithmetic is checked before writes. These are prototype admission
limits, not capacity or throughput guarantees.

## Main file

Two 16 KiB superblocks occupy offsets 0 and 16384. Each contains:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | ASCII `GLIFR001` |
| 8 | 4 | Format version, 1 |
| 12 | 4 | Page bytes, 16384 |
| 16 | 8 | Committed generation |
| 24 | 8 | Absolute payload offset |
| 32 | 8 | Payload length |
| 40 | 4 | Payload CRC32C |
| 44 | 4 | Whole-superblock CRC32C |
| 48 | 8 | Database identity, low word |
| 56 | 8 | Database identity, high word |
| 64 | 16320 | Reserved, zero |

The randomly generated 128-bit identity is a binding token for the WAL, not a
cryptographic authentication mechanism. Generation zero denotes a new database:
offset, length and payload checksum are zero. Every subsequent root is aligned to
16 KiB at or beyond offset 32768. Payload bytes are immutable and append-only;
gaps created by alignment are not interpreted. A zero-length payload is valid.

When both slots validate, identities must agree and equal generations must name
identical roots. The highest valid generation is authoritative. Its payload must
fit in the file and pass its checksum; corruption of the selected payload does
not cause fallback to an earlier root. One invalid superblock may be tolerated
using its valid peer. Both slots mirror the latest generation before a successful
commit returns. The underlying file is never replaced or renamed by the engine.

An existing empty file is corruption, rather than an instruction to initialize.
Creation initializes both slots and synchronizes the file. POSIX creation also
synchronizes the parent directory. Windows directory-entry durability has not yet
been qualified; `FlushFileBuffers` is used for file contents only.

## Separate WAL

The WAL is either empty or one complete transaction frame. Its 64-byte header is:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | ASCII `GLIFW001` |
| 8 | 4 | Version, 1 |
| 12 | 4 | Reserved, zero |
| 16 | 8 | Target generation |
| 24 | 8 | Payload length |
| 32 | 4 | Payload CRC32C |
| 36 | 4 | Header CRC32C |
| 40 | 8 | Database identity, low word |
| 48 | 8 | Database identity, high word |
| 56 | 8 | Reserved, zero |

Exactly `length` payload bytes follow. The final 32-byte commit marker contains:

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 8 | ASCII `GLIFC001` |
| 8 | 8 | Target generation |
| 16 | 8 | Payload length |
| 24 | 4 | Marker CRC32C |
| 28 | 4 | Reserved, zero |

Extra bytes after a complete frame are corruption. A frame with a complete
length but an invalid header, marker or payload checksum fails closed and is
retained. A WAL shorter than its header, or a valid bound header whose declared
payload and marker are incomplete, is uncommitted and cleared. This policy may
reject some torn uncommitted marker writes; it deliberately prefers rejection
over silently accepting malformed complete records.

## Commit ordering and outcomes

An exclusive native lock on the main file is held for the entire object lifetime.
Another owner is rejected with `busy`, including a second handle in the same
process. Individual `SnapshotFile` methods require external serialization. The
engine serializes access and shares snapshots among its transactions. External
replacement, mutation, unlinking and copying of live database/WAL files are
unsupported.

Each commit requires exactly `current_generation + 1`, without wraparound:

1. Prepare a bounded private payload copy and validate limits.
2. Truncate the WAL; write header, payload and commit marker; synchronize the WAL.
3. Append payload to the main file; synchronize the main file.
4. Write the first superblock (slot `generation % 2`); synchronize the main file.
5. Mirror the other superblock; synchronize the main file.
6. Truncate the WAL to zero; synchronize the WAL.
7. Publish the cached in-process snapshot and return success.

No acknowledgement precedes these synchronization calls. An I/O error after the
WAL is first touched produces an `indeterminate` outcome and poisons the open
object. Reads and further commits are rejected until all owning handles are
released and the file is reopened. Errors before touching the WAL are known
rejections. A failed commit must not be automatically retried as if rollback were
proven. Ordinary memory admission errors and generation conflicts do not poison
the object.

## Recovery

Open validates the superblocks and selected checkpoint, then examines the WAL.
A complete valid WAL must belong to the database identity and either name the
selected generation with the identical payload, or its immediate successor.
The latter is appended and checkpointed with the same root publication order.
An already checkpointed frame is idempotent; both slots are repaired before WAL
retirement. A complete WAL is replayed even when its caller may not have received
a successful commit response. Older, skipped or divergent generations fail closed.

Recovery failures leave complete invalid WAL bytes intact for investigation.
The implementation does not salvage corrupt databases or recover both destroyed
superblocks from a WAL alone. CRC32C detects accidental errors and does not defend
against adversarial alteration.

## Verification and residual risks

`tests/storage_tests.cpp` covers reopening, mirrored superblocks, one damaged
superblock, committed-payload corruption, complete and incomplete WAL fixtures,
idempotent recovery, database identity binding, generation disagreement, size
admission, empty-file rejection, exclusive ownership, and generation wraparound.
Fixtures construct bounded protocol states; they do not substitute for process
kill, real disk-full/quota, short-I/O injection, scheduler, or power-loss campaigns.

The append-only file has no space reclamation and eventually rejects writes at
1 GiB. Whole-snapshot copying and bitwise CRC32C are correctness-oriented starting
points with no performance claim. Native filesystem/device semantics, Windows
directory creation, duplicated network filesystems, torn writes, firmware caches,
and physical power loss remain unqualified. The required page-size comparison
between 4, 8, 16 and 32 KiB remains a future experiment.
