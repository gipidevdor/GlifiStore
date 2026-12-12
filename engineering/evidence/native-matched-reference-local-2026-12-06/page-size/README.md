# Reference page-size control

The [procedure](protocol.md) changes the reference page size before WAL
and schema creation. It checks the effective size after configuration
and again after reopening. The same binary measures both sizes. All
144 matched pairs passed the existing result oracles.

## Selected medians at 100,000 rows

| Timed file interval | GlifiStore, 4 KiB cohort | Reference, 4 KiB | GlifiStore, 16 KiB cohort | Reference, 16 KiB |
| --- | ---: | ---: | ---: | ---: |
| Bulk INSERT through WAL retirement | 18.006 ms | 46.102 ms | 17.971 ms | 42.043 ms |
| Primary-key UPDATE through WAL retirement | 14.996 ms | 11.026 ms | 15.007 ms | 11.485 ms |

The UPDATE total includes statement preparation through commit and WAL
retirement. Reference COMMIT alone has medians of 7.916 and 7.870 ms at
4 KiB and 16 KiB. The corresponding TRUNCATE checkpoint medians are
4.023 and 4.032 ms. The WAL file lengths before checkpoint are 4,152
and 16,440 bytes.

Across matched block and trial ordinals the reference ratio of 4 KiB
time over 16 KiB time is 1.105 for bulk INSERT and 0.999 for the full
UPDATE interval. The ratio derives from paired samples. The table
gives each cohort's own median.

## Reproduction

Prepare the same out-of-tree native Release build and the same reference
library as for the stock campaign. Use an empty working directory and
absolute `SOURCE`, `BUILD`, `WORK` and `EVIDENCE` paths. The audited
source is `5c23115931bee0b995cea1f1f4d99c6ce8c71dea`.

```sh
mkdir -p "$WORK/benchmarks"
set -- "$SOURCE"/benchmarks/*_comparison.cpp
test "$#" -eq 1 && test -f "$1"
cp "$1" "$WORK/benchmarks/"
(cd "$WORK" && gzip -dc "$EVIDENCE/page-size.patch.gz" | git apply)
python3 "$SOURCE/engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py" \
    "$BUILD" "$WORK/benchmarks/${1##*/}" "$WORK/page-size-audit"
LC_ALL=C PYTHONDONTWRITEBYTECODE=1 python3 "$EVIDENCE/run-page-size.py" \
    --binary "$WORK/page-size-audit" --scratch "$WORK" --output "$WORK/results" \
    --revision 5c23115931bee0b995cea1f1f4d99c6ce8c71dea --reference-version 3.54.1
```
