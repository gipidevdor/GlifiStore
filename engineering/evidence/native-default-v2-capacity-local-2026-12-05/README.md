# Default SQL capacity on one GlifiStore file

Native Apple M4 arm64, macOS 27.2.1 (26B131), 16 GiB RAM, Apple Clang 21.0.0,
SDK 27.2 and C++23 Release. Each independent process opened one fresh
`.gsdb` with the public default API and inserted one million rows with
30 non-null BIGINT columns in 31,250 SQL statements of 32 rows each.

The fixture checks the next row is rejected while the transaction still
sees the complete admitted set. It commits, verifies the exact COUNT and
all 30 cells of a keyed row, applies and reads a private point update,
rolls it back and verifies the original row. It closes the handles and
checks count and point values after reopening the same file.

| Default SQL file path | Committed rows | Columns | Checkpoint file bytes | Rollback and reopen |
| --- | ---: | ---: | ---: | --- |
| Delta | 1,000,000 | 30 | 270,041,088 | Passed |
| Explicit consolidation | 1,000,000 | 30 | 270,041,088 | Passed |

The [admission outcomes](admission.json) retain the durable dimensions and
the exact COUNT and point-result digests for both runs. The V2 encoded catalog
is limited to 320 MiB and SQL result and work budgets still apply. The
reference profile's default database file capacity is larger.

## Verification

The final profiles ran on a detached copy of the working sources with pinned
formatting. The source manifest identifies that copy while work on other
changes continued in the main checkout.

- [Release](release-tests.log) passed all six focused CTest entries.
- [ASan/UBSan](verify-tests.log) passed all 87 entries, including the independent
  reference SQL logic checks. The [installed consumer](verify-consumer.log) passed.
- [ThreadSanitizer](races-tests.log) passed all 13 entries.
- The engine probes check 64 join sources, rejection of the 65th before binding
  and evaluation at the admitted nesting limit. Catalog and file probes check
  the exact cell and image ceilings, rejected over-limit WAL extents and
  recovery of an incomplete valid WAL at its maximum target extent.

One intervening sanitizer run received `database is already open` at the
immediate reopen for the `exact_dot_command` CLI case. Replaying the retained
fixture returned the expected SQL diagnostic and `3\t60` output. The same CLI
test passed five clean repetitions with the unchanged executable. The cause
of the transient lock rejection was undetermined.

## Reproduce

Configure and build locally with the reference comparison target enabled
using the [recorded build options](build-configuration.txt).
The capacity witness uses only the native engine. Supply a fresh writable
scratch directory as `scratch` and remove it after the checks.

```sh
record=engineering/evidence/native-default-v2-capacity-local-2026-12-05
cmake --preset release -G Ninja \
  "$(sed -n 's/^comparison-option=//p' "$record/build-configuration.txt")" \
  "$(sed -n 's/^reference-option=//p' "$record/build-configuration.txt")"
cmake --build --preset release --target glifistore_reference_scale
build/glifistore_reference_scale delta durable single 1000000 30 "$scratch/delta" --capacity
build/glifistore_reference_scale consolidated durable single 1000000 30 "$scratch/consolidated" --capacity
scripts/dev.sh verify
scripts/dev.sh races
```

[Default V2 model](../../../docs/spec/models/default-v2-capacity.md) ·
[Decision](../../../docs/adr/0042-default-v2-catalog-capacity.md) ·
[Source digests](SOURCE_SHA256SUMS) · [Artifact digests](SHA256SUMS)
