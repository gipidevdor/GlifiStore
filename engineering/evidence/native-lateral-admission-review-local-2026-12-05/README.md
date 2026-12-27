# LATERAL admission and correctness review

GFS-EVID-NATIVE-LATERAL-ADMISSION-20261205 covers GFS-SQL-001,
GFS-SQL-VERIFY-001 and GFS-MODEL-001. The reviewed implementation is the local
checkout based on `0e341d395f8a9ef6a1cbd41b66510851438b9e2b`. The native host is
macOS 27.2.1 (26B131) arm64 on Apple M4 with SDK 27.2, Apple Clang 21.0.0,
CMake 4.5.1 and Ninja 1.13.2.

## Defensive source review

The Codex Security workbench launch rejected the Git checkout. This evidence
records a local source and test review of the recent joined-table and lateral
query paths. The review followed caller-supplied SQL and typed parameters into
the owning AST, prepared SELECT metadata, pinned catalog and materialized query
result. Transaction reads continued to use the ordinary source observation and
revision validation boundary. [Security policy](../../../SECURITY.md) ·
[Joined-table model](../../../docs/spec/models/relational-joins.md) ·
[LATERAL model](../../../docs/spec/models/sql-lateral.md)

| Reviewed boundary | Checked obligation |
| --- | --- |
| Parser context | Reserve contextual `ON` and `USING` at a pending qualified join condition. Carry that context through its unparenthesized right operand and reset it inside parentheses or at a comma. Explicit or quoted aliases retain their ordinary spelling. |
| Prepared scope and labels | Resolve each source against its own qualified and unqualified names. Admit owned result labels and rewritten aliases against the live statement byte allowance before copying them. Release the allowance with its prepared owner. |
| TEXT ownership and residual filters | Borrow typed cells only while their supplying frame or immutable input is live, and own values emitted in result rows. Reuse prepared residual metadata and constant text patterns within one call, keeping captured values per invocation and preserving the logical work and error prefix. |
| Packed layout and ordered work | Check both the schema and the actual packed row layout before SIMD or packed lookup admission. Respect the scalar route, encounter ordinals and decisive projection, FETCH and work boundaries. |

## Executable witnesses

- The frontend oracle `test_lateral_sources` checks contextual aliases for
  standalone, comma, CROSS and NATURAL sources, enclosing qualified conditions,
  parenthesized scope boundaries, explicit aliases and quoted names. The SQL
  logic rejection fixture uses explicit aliases to disambiguate forbidden join
  conditions. [Frontend suite](../../../tests/sql_tests.cpp) ·
  [SQL logic fixture](../../../tests/sql_logic/glifistore/relational-join-errors.slt)
- The `lateral_text_rows` oracle compares complete owned results across repeated
  supplying frames, including NULL inputs, pattern matching, captured CASE
  output, DISTINCT and MIN. The scope and rejection witnesses cover an empty
  invocation, effective zero FETCH, a later reached failure and preservation of
  earlier transaction-private rows. [Relational integration](../../../tests/relational_integration_tests.cpp)
- The packed witnesses cover width-one parity, wider and consolidated layouts,
  the independent mask oracle through 64 cells, checked monotone and inverted
  key order, and the exact predicate work boundary. [Packed witnesses](../../../tests/relational_integration_tests.cpp)

## Native verification

The ASan/UBSan profile passed all 87 CTest entries with the external SQL
reference enabled. The installed-package consumer passed its standalone
quickstart test. The separate ThreadSanitizer profile passed all 13 CTest
entries, including relational integration and writer conflicts.

- [Sanitizer tests](verify-tests.log) and [command](verify-tests.log.command)
- [Installed consumer](verify-consumer.log) and [command](verify-consumer.log.command)
- [ThreadSanitizer tests](races-tests.log) and [command](races-tests.log.command)

Run the pinned formatter and its check mode, the documentation and corpus
checks, `scripts/dev.sh verify` and `scripts/dev.sh races`. Use an exclusive
`GLIFISTORE_TEST_DIRECTORY` for each native test invocation. The
[source manifest](SOURCE_SHA256SUMS) identifies the checked working tree bytes.
[Artifact digests](SHA256SUMS)

The paired Release timings describe the executor from the prior campaign.
[Historical LATERAL measurements](../native-lateral-local-2026-12-05/README.md)
