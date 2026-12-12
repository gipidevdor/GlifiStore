# Native checks for the single-table SQL expansion

Apple M4 arm64, macOS 27.2.1 (26B131), Apple Clang 21.0.0,
macOS SDK 27.2, C++23. The [source manifest](SOURCE_SHA256SUMS)
identifies the changed implementation, reviewed models and test inputs.

The native SQL and engine tests verify projected row identity and ordering,
pagination across distinct rows, group filters, exact nullable extrema,
range predicates and Boolean truth tests. Fixtures check error precedence,
bounded text comparison work, type and parameter rejection, and borrowed
inputs across consolidated, mixed, pinned and reopened snapshots.
The common SQL logic fixture supplies independent expected values and runs
against both engines for the shared dialect. Native-only tests also exercise
SYMMETRIC, UNKNOWN and exact typed values.
A [CLI fixture](cli-smoke.txt) also composes the new expressions on a
consolidated table and [returns its expected rows](cli-smoke.log).

Run the Release correctness profile with the independent reference library
version 3.54.1 and the pinned formatter. Set `BUILD` to a disposable directory
and run the [native configuration command](configure-release.command) from the
repository root. Run the same sanitizer and race profiles in the checkout.

```sh
cmake --build "$BUILD" --parallel 7
ctest --test-dir "$BUILD" --output-on-failure --parallel 5
scripts/dev.sh verify
scripts/dev.sh races
```

[Release and differential tests](release-tests.log) ·
[ASan and UBSan](verify-tests.log) ·
[Installed consumer](verify-consumer.log) ·
[ThreadSanitizer](races-tests.log)

The [coverage map](../../../docs/spec/sql-conformance.md) tracks the later
relational features and normative clause mapping. The observations support
the recorded local implementation and fixtures.
