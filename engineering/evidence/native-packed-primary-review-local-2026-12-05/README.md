# Packed BIGINT primary-key verification

GFS-EVID-NATIVE-PACKED-PRIMARY-20261205 covers native C++23 execution,
catalog codecs, transactions and snapshot ownership. Replay the two patches
of the [preceding native verification](../native-pass-reuse-local-2026-12-05/README.md)
and confirm its candidate source manifest. Apply [this change](packed-primary.patch)
and check [its source digests](SOURCE_SHA256SUMS). The two captured native
trees include the capacity and paged-insert work already present in both
arms. The new patch is relative to that shared source.

## Ownership and refinement

A schema of non-null BIGINTs uses signed cells in every delta block.
An eligible primary key shares the representation. A `Value` cell on
this Apple arm64 build occupies 32 bytes. A signed cell occupies eight.
Keys are examined in encounter order and referenced by their stable
storage. Read and write ordinals skip logical gaps. A point update detaches
the affected path and block. A point delete installs the gap without
copying or clearing its signed cells. Mixed and nullable schemas retain
their ordinary typed-cell representation.

Signed cells keep the existing wire tags and little-endian payloads.
A decoder checks each admitted prefix key before reporting a malformed
later cell. A writer whose span cannot fit the remaining extent reuses
the checked encounter order for cells and keys. The tests cover the
first diagnostic, signed extremes, pinned predecessors, signed keys
across a consolidated base and delta, gaps across block boundaries,
the fixed-width file route, exact paged records and offline import.

The [ownership model](../../../docs/spec/models/delta-row-ownership.md)
sets the memory and visibility bounds. The
[primary key model](../../../docs/spec/models/memory-primary-key-lookup.md)
covers dense, ordered and general key admission. The
[codec model](../../../docs/spec/models/catalog-ordered-bigint-keys.md)
covers canonical records and checked failures.

## Native checks

The recorded source passed 90 CTest entries in Release and 90 in
ASan/UBSan, using the native reference test options. ThreadSanitizer
passed the 13 concurrency entries and the separate competing writer
fault check. The installed package passed the standalone CMake consumer
check collected in the log below.

- [Native environment](environment.txt)
- [Release](release-tests.log)
- [ASan/UBSan](sanitizers-tests.log)
- [ThreadSanitizer concurrency](races-tests.log)
- [ThreadSanitizer writer fault](races-writer-tests.log)
- [Installed package](installed-consumer.log)

The native checks cover the exercised input shapes and schedules.
Main-memory cost still includes catalog and directory owners, decoded
rows, bounded staging and consumer-owned output. Formal equivalence,
complete allocation-failure coverage and power-loss qualification
remain open.
