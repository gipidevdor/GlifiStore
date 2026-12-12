# Relational SELECT and structured predicates

GFS-EVID-NATIVE-RELATIONAL-20261205 covers GFS-SQL-001 and GFS-TX-TABLE-001.
The host ran macOS 27.2.1 (26B131) on Apple M4 arm64, SDK 27.2, Apple Clang
21.0.0, CMake 4.5.1 and Ninja. The external SQL reference reported 3.54.1.
The source base was revision `0e341d395f8a9ef6a1cbd41b66510851438b9e2b`.

| Witness | Checked outcome |
| --- | --- |
| Nullable join bags | Independent nested pair enumeration covers all 169 pairs of bags of zero through two rows over NULL, 0 and 1. Four join types and two ON shapes produce 1,352 typed result comparisons, preserving duplicate multiplicity. |
| Common SQL logic | The same fixed expected result runs on both engines. Cases cover joined windows, subquery filtering, peer ranks, grouped outer counts, empty membership and scalar results. |
| Query API and transaction state | A single parameterized query combines all five feature families before and after consolidation. Separate schedules check read-your-writes, conflicting revisions and concurrent creation of an absent source. Paged reopen and an older reader exercise different snapshot generations. |
| Frontend and evaluator | Native cases exercise complete and incomplete grammar, scoped names, array degree and domains, JSON syntax and strict paths, token boundaries, projection cardinality, grouping, ordering and checked limits. |

## Native verification

The complete ASan/UBSan run passed 87 of 87 CTest entries. The installed
consumer passed. The separate ThreadSanitizer run passed 13 of 13 entries
including the relational transaction test. A dedicated boundary schedule exercises the
256th table observation, the rejected 257th source and the resulting write conflict.
The complete coverage campaign
produced 46 per-executable reports. Source coverage is specific to the
instrumented binary. Two sibling subqueries exercise the shared row and byte caps
with individually admissible inputs. The scoped static analysis used clang-tidy
23.1.6. Native fuzzing completed 10,000 SQL frontend inputs, 10,000 catalog
inputs and 3,886 snapshot inputs within its run and time budgets.

- [Sanitizer tests](sanitizer-tests.log)
- [ThreadSanitizer tests](races-tests.log)
- [Installed consumer](installed-consumer.log)
- [Coverage tests](coverage-tests.log) and [per-binary coverage review](coverage-review.txt)
- [Fuzzing counts](fuzz-results.log) and [static analysis](static-analysis.log)
- [Source digests](SOURCE_SHA256SUMS)

During an earlier run a fault-injection child reported an already-open
scratch database before reaching its selected cut. Repeating the shard in a
fresh temporary directory passed, as did the complete sanitizer suite there.
The cause of the one transient lock result was not established.
[Initial diagnostic](initial-fault-diagnostic.log) and [isolated rerun](fault-recheck.log).

## Reproduction and limits

Use the native CMake presets, the pinned formatter and an installed external
reference with the required resource-limit API. Set
`GLIFISTORE_TEST_DIRECTORY` to an exclusively created temporary parent.
Run `scripts/dev.sh verify`, `scripts/dev.sh races`, `scripts/dev.sh coverage`
and `scripts/dev.sh analyze`. For `scripts/dev.sh fuzz`, select a native
compiler with libFuzzer using `GLIFISTORE_FUZZ_CXX`.
The [property suite](../../../tests/property_tests.cpp),
[integration suite](../../../tests/relational_integration_tests.cpp) and
[SQL logic corpus](../../../tests/sql_logic/README.md) retain the executable
oracles. Broader SQL conformance, all possible schedules and performance
qualification remain open.
