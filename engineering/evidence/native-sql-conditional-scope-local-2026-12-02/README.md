# Native checks for conditional SQL and single-relation scope

Apple M4 arm64, macOS 27.2.1 (26B131), Apple Clang 21.0.0, macOS SDK 27.2
and C++23. The [source manifest](SOURCE_SHA256SUMS) records the verified
implementation, models and fixtures.

The native tests exercise CASE branch evaluation, exact scalar list
membership, nullable predicates, UTF-8 wildcard and escape handling,
malformed inputs and bounded work, including under repeated partial matches.
A small independent dynamic-programming oracle verifies 1,275 LIKE
subject and pattern pairs. Relation scope tests exercise alias hiding,
quoted identifiers, projected qualified sort keys and source binding
on empty windows, delta, consolidated, pinned and reopened inputs.
The common SQL logic fixture submits twelve expected-result queries
to each engine using the shared dialect.
The [CLI input](cli-smoke.txt) combines conditional expressions, membership
and escaped character matching on a consolidated table. The
[CLI result](cli-smoke.log) records the exact ordered rows.

Set `BUILD` to a disposable directory and apply the
[native configuration command](configure-release.command) from the
repository root. The recorded reference version is 3.54.1.

```sh
cmake --build "$BUILD" --parallel 7
ctest --test-dir "$BUILD" --output-on-failure --parallel 5
scripts/dev.sh verify
scripts/dev.sh races
```

[Release and differential tests](release-tests.log) ·
[ASan and UBSan](verify-tests.log) · [Installed consumer](verify-consumer.log) ·
[ThreadSanitizer](races-tests.log)

See the [current coverage and later milestones](../../../docs/spec/sql-conformance.md).
The evidence applies to the recorded local configurations and witnesses.
