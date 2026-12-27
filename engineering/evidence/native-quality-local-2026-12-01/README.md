# Native maintainability and snapshot acquisition review

The local checkout was compared with the preceding working sources over
`86fe0f316a6b3726fe29f76c21ce71899ea038f6`. Tests and measurements ran on
Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2 and Apple Clang 21.0.0.
The manifest identifies the integrated sources. Each probe records its
isolated baseline, comparison scope and reproduction commands.
[Source manifest](SOURCE_SHA256SUMS)
[Preceding pass](../native-block-suffix-local-2026-12-01/README.md)

The SQL executor shares direct COUNT operand recognition, point key operand
reading and the existing statement work constants. The paired Release
witnesses yielded 219 exact comparisons. The four-participant count measured
13.38 to 13.30 µs in the confirmation window. Median paired ratios per
COUNT case ranged from 0.986 to 1.022. Point and range paired ratios ranged
from 0.960 to 0.985. Both versions passed the scoped Release engine test.
[SQL results](https://github.com/gipidevdor/GlifiStore/blob/2a9c8fac94ba20a0662a2275d5cdcc452989b3ec/engineering/evidence/native-quality-local-2026-12-01/execution/sql-refactor-paired.csv)
[Reproduction](execution/reproduction.txt)

The catalog shares the required BIGINT schema condition and typed private
row preparation. The nine Release pairs cover seven shapes with exact
reopened rows, payloads, re-encoding and extent. Median paired ratios were
within 0.95% of the control. The inline regression checks the precedence of
an earlier schema violation over a malformed later cell. A larger decoder
refactor and shared BIGINT selection bitmap variants were rejected after
native control regressions.
[Catalog results](https://github.com/gipidevdor/GlifiStore/blob/2a9c8fac94ba20a0662a2275d5cdcc452989b3ec/engineering/evidence/native-quality-local-2026-12-01/storage/catalog-schema-paired.csv)
[Reproduction](storage/reproduction.txt)

Snapshot acquisition copies the shared owner using the pointer from the
validating load. The source refinement also covers the case where a later
allocation reuses the candidate address. The native Release snapshot wrapper
has identical assembly. The staged interleavings observe different addresses.
The focused native suite passed with ASan/UBSan and ThreadSanitizer.
[Snapshot model](../../../docs/spec/models/engine-concurrency.md)
[Reproduction](publication/reproduction.txt)

Integrated verification uses the accepted working sources.
[`scripts/dev.sh verify` tests](asan-ubsan.log)
[Installed consumer](installed-consumer.log)
[`scripts/dev.sh races` tests](tsan.log)

The native `scripts/dev.sh coverage` profile passed all 64 tests and
produced 45 per-executable reports. The table extract records mapped
lines and branch outcomes for the touched sources in their named test
executables. Reports share production sources, and the counts apply
to the named executable only. Repeat the profile and read `data[0].files`
in the corresponding `build/verification/coverage/reports/<executable>/summary.json`.
[Coverage counts](coverage-summary.csv)
[Coverage toolchain](coverage-environment.log)
[Coverage tests](coverage-tests.log)
