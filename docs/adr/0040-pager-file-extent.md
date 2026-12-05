# ADR 0040: bound the Foundation pager file by its admitted geometry

Date: 2026-12-05. Status: accepted for this bounded prototype increment.
Requirement: [GFS-PAGER-001](../../engineering/project.json).

The Foundation pager has a format-wide file length bound. Reopen also checks
that the last allocated record fits. These checks alone admit bytes beyond the
last record allowed by the selected metadata. An admitted write can only address
records within that geometry.

After selecting the map and matching the requested settings, require the file to
end at or before the exclusive end of its largest permitted record. Keep the
last allocated record's end as the lower bound. Between these bounds, a free
record can have retained bytes after deallocation or a partial record after an
interrupted allocation. The pager does not inspect or truncate those bytes at
open. Unconditionally stripping a tail would introduce a write at reopen and
leave less evidence of a fault.

An out-of-geometry extent returns `corruption` with no handle and no file
mutation. The selected superblock, binary format and write order remain the
same. Files produced by the admitted pager operations require no migration.
This decision applies only to the independent Foundation pager.

The [operational model](../spec/models/storage-foundation.md#independent-pagefile)
defines the extent calculation and admission order.
[Page tests](../../tests/page_tests.cpp) cover the exact limit, a partial free
tail, an oversized extent, settings mismatch and subsequent allocation. The
length check does not verify the checksums of all allocated records or qualify
physical durability.
