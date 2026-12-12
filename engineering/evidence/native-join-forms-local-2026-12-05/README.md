# Native verification of joined and derived sources

GFS-EVID-NATIVE-JOIN-FORMS-20261205 covers GFS-SQL-001, GFS-SQL-VERIFY-001 and
GFS-TX-TABLE-001. The host ran macOS 27.2.1 (26B131) on Apple M4 arm64, SDK
27.2, Apple Clang 21.0.0, CMake 4.5.1 and Ninja 1.13.2. The source base was
`0e341d395f8a9ef6a1cbd41b66510851438b9e2b` with the local source and test changes
identified by [source digests](SOURCE_SHA256SUMS).

| Witness | Checked outcome |
| --- | --- |
| Nullable join bags | Independent pair enumeration checks 169 pairs of bags of zero through two rows over NULL, 0 and 1. Four join modes and four matching forms yield 2,704 typed result comparisons, including merged cells and duplicate multiplicity. |
| SQL logic | The corpus contains 13 scripts, 417 records and 242 query assertions. The joined-table script checks 23 explicit query results on both GlifiStore and the external SQL reference. The native rejection script exercises missing and ambiguous names, alias bounds and invalid operands. |
| Native API | The integration suite checks projection order, retained source qualifiers, merged aliases and mixed numeric keys, binding before derived row evaluation, zero FETCH, and read dependency conflicts on a derived table. |

## Integrated native run

`scripts/dev.sh verify` passed all 87 ASan/UBSan CTest entries, including the
common relational queries on both engines, the nullable bag oracle and the
relational integration test. The installed consumer also passed. The separate
`scripts/dev.sh races` run passed all 13 ThreadSanitizer CTest entries, including
the relational integration and concurrent writer tests.

- [Sanitizer tests](verify-tests.log) and [test command](verify-tests.log.command)
- [Installed consumer](verify-consumer.log) and [consumer command](verify-consumer.log.command)
- [ThreadSanitizer tests](races-tests.log) and [race test command](races-tests.log.command)

## Reproduction and limits

Use the native CMake presets, the pinned formatter, and an external SQL
reference with the required resource-limit API. Set `GLIFISTORE_TEST_DIRECTORY`
to a freshly created temporary parent for the native tests. Run
`scripts/dev.sh verify` and `scripts/dev.sh races`. The [common SQL
fixture](../../../tests/sql_logic/common/relational-joins.slt), [property
suite](../../../tests/property_tests.cpp) and [relational integration
suite](../../../tests/relational_integration_tests.cpp) retain executable
oracles. The evidence covers the admitted forms and tested schedules. Full
SQL conformance and native performance qualification remain open.
