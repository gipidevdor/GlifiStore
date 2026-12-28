# Verification profiles

GlifiStore separates frequent feedback from longer campaigns. The
[mandatory C++23 policy](cpp23-policy.md) defines the source rules and review
obligations; this guide describes when to exercise the controls. All results
remain scoped evidence for an architectural prototype, not release acceptance,
SQL conformance or certification.

## Everyday changes

Run the quick profile while editing. For changes to runtime behavior, follow
it with the sanitizer profile.

```sh
scripts/dev.sh check
scripts/dev.sh verify
```

If the test process cannot write to the home cache, set a writable scratch
parent before running the profile. For example, from the repository root
use `export GLIFISTORE_TEST_DIRECTORY="$PWD/build/test-scratch"`.
The [grammar generation check](../../cmake/CheckGrammarGeneration.cmake) and
[native test fixtures](../spec/models/native-test-scratch.md) create their
own subdirectories there.

The first profile configures a Debug build, checks formatting/workflows and runs
the quick-labelled tests without instrumentation. It excludes the property,
fuzz, coverage and static-analysis campaigns. The second
uses ASan/UBSan and the complete native suite. Fatal compiler diagnostics, checked
expected-result API probes, grammar provenance, source policy and traceability
validation remain mandatory. Unsupported checks must fail explicitly or be
recorded as an unavailable campaign; an absent tool or empty test selection must
not count as success.

The native workflow runs for every pull request and main-branch push, including
documentation and requirement changes. Both jobs install and check the pinned
formatter. The ASan/UBSan job checks workflow definitions, runs the full native
suite and verifies an installed-package consumer. The TSan job builds the race
target and selects the concurrency-labelled tests, including their CTest
fixtures. See the [native workflow](../../.github/workflows/native.yml) for
the exact job steps.

For a concurrency change, run the race profile locally as well:

```sh
scripts/dev.sh races
```

The labelled selection is an explicit maintained test contract, not automatic
dependency inference. Add the concurrency label when a new test exercises shared
state, worker lifetime or publication. TSan is separate from ASan/UBSan; neither
sanitizer proves all possible schedules. Controlled barriers and deterministic
boundary cases complement scheduler-dependent stress.

The combined `engine` test has a 120-second deadline in the ThreadSanitizer
profile. The test exercises the qualified comparison and operator paths when
the native SDK admits them. A deadline still reports a verification failure.

Select additional mandatory local campaigns from the change's reviewed impact:

| Change | Required verification before handoff |
| --- | --- |
| Documentation or traceability only | `check`, including assurance metadata; review commands and claims |
| Runtime C++ behaviour | `verify` and the relevant regression/property cases |
| Shared state, publication or worker lifetime | `verify` and `races` |
| Lexer, parser or catalog decoding | `verify` and `fuzz`; retain a seed/reproducer for a discovered failure |
| Ownership, lifetime or size/range logic | `verify` and `analyze`; add boundary/failure cases |
| New behavioural branches or error paths | Inspect `coverage` reports and map missed relevant transitions to tests or explicit residual obligations |

Apply the union when a change spans several rows. Record why a profile does or
does not apply; do not infer impact solely from a filename. Scheduled execution
provides additional campaigns, not a substitute for the relevant local checks.

### Documentation and retained measurements

Check the source naming policy, exercise the publication fixture and
generate the single-page site, text index and Doxygen reference.

```sh
cmake -P scripts/check-documentation.cmake
cmake -DROOT="$PWD" -DBINARY_DIR="${TMPDIR:-/tmp}" -P cmake/CheckDocumentationPolicy.cmake
cmake -P scripts/build-pages.cmake
```

Follow the [publication checklist](github-publication.md#build-and-publish)
for `build/pages/index.html` and `build/pages/llms.txt`. Run changed CLI examples
against a fresh V3 file and close and reopen it where the guide describes
persistence. The installed-package smoke check compiles and runs the C++ example
included in the generated first-session guide.
[Build and preview](building.md#preview-the-runtime-guide-and-c-api) ·
[Installed package](building.md#verify-the-installed-cmake-package)

For a measurement summary, tie each value to its source revision, layout and
timed boundary. Keep first-call, repeated-call and process peak RSS observations
distinct. The [comparison guide](reference-comparison.md) identifies campaign
records and their original commands. The
[retention registry](../../engineering/benchmark-retention.json) identifies
the campaigns with accepted raw observations in the checkout.

## Extended campaigns

On macOS the full native suite includes `paged_fault` and
`concurrent_writer_fault`. They use a private instrumented VFS and engine.
The paged campaign checks native write, resize and synchronization outcomes
against the exact old and target roots. The writer campaign checks the same
failure boundary through public SQL, including pinned readers and independent
writes. Native process termination leaves the kernel cache running. Synthetic
no-space errors do not fill a filesystem. Production libraries carry no
fault observer state.

The [commit-cost experiment](commit-benchmark.md) is opt-in. It measures
publication through the public V3 path in an optimized native build.

The extended workflow runs static analysis for each pull request and push to
`main`. Static analysis, coverage and bounded fuzzing also run on Sunday at
04:17 UTC and through the manual profile selector. They remain available locally:

```sh
scripts/dev.sh analyze
scripts/dev.sh coverage
scripts/dev.sh fuzz
```

Static analysis includes the native tools, tests, benchmarks, Metal adapters,
quickstart and compile-only fuzz harnesses. Install the SQL verification
reference development library for the comparison targets in this profile.
Static analysis complements compiler warnings and runtime tests. Review a finding
against the actual ownership/error contract before changing code. Do not broadly
suppress a diagnostic to make a campaign green; document narrow justified
exclusions and retain tool diagnostics. Analyzer success is not proof of absence
of defects.

Coverage records the exercised source with the matching compiler/profile tools.
Profiles and reports are isolated by executable. Overlapping source/header reports
must not be summed or averaged into a global percentage; binaries without observed
execution are listed explicitly. Profile/mapping diagnostics invalidate a report.
Inspect missed paths and map relevant requirements to tests. Do not infer MC/DC,
independent verification, tool qualification or a percentage of correctness from
line/branch measurements. Numerical acceptance thresholds require a reviewed
baseline and explicit scope; a generated report alone does not close a gate.

Fuzzing uses native C++23 harnesses, bounded input sizes, a bounded run budget and
reproducible seed inputs where supported. Sanitizer failures or violated invariants
fail the campaign. Keep a minimized reproducer as a regression; remove redundant
generated corpus growth and scratch once useful evidence is retained. A completed
budget does not establish exhaustive parser, codec or SQL-semantic coverage.

The initial fuzz profile configures a 10,000-execution budget and a 20-second
fuzzer time limit per harness. These are campaign controls, not a worst-case
execution-time guarantee. Static analysis requires a compatible `clang-tidy`; the extended
CI job uses an existing tool or installs LLVM only when absent. It records the
actual version rather than claiming the hosted analyzer/SDK is a qualified pinned
toolchain. The analysis configuration verifies that the installed tool recognizes
the selected [C++ Core Guidelines checks](cpp23-policy.md#c-core-guidelines).
Coverage uses the matching native LLVM profile/coverage tools.

Fuzzing additionally requires a compiler with a usable libFuzzer/ASan/UBSan runtime,
not just a Clang version identifier. Configuration performs a runtime-link probe
and rejects an incomplete toolchain. A selected Apple toolchain can omit libFuzzer.
Use an explicitly installed complete LLVM compiler when needed, for example:

```sh
GLIFISTORE_FUZZ_CXX=/opt/homebrew/opt/llvm/bin/clang++ scripts/dev.sh fuzz
CXX=/usr/bin/clang++ scripts/dev.sh check
```

These paths are examples for a native macOS setup; select the installed tools on
the actual host. `GLIFISTORE_FUZZ_CXX` applies to the fuzz profile, and `CXX` can
select a compiler for any profile. The runner detects an explicit compiler change
and uses a fresh CMake cache in the same tree while retaining verification logs
and tooling. Restore an explicit native compiler for a subsequent campaign when
required. Raw CMake presets do not switch a configured compiler automatically.
The extended fuzz CI job locates or installs complete LLVM before selecting its
compiler; it does not graft a runtime archive from another compiler onto Xcode.

Workflow validation requires the exact version in `.actionlint-version`:

```sh
cmake -P scripts/check-workflows.cmake
```

This local command performs no network access. It uses an exact-version local
executable or a previously verified archive cache. The explicit CI bootstrap
`cmake -DDOWNLOAD=ON -P scripts/check-workflows.cmake` can download a macOS arm64
or x86_64 archive from the official versioned release. Its SHA-256 must match
`.actionlint-checksums` before extraction; cached archives are checked again before
reuse. `ACTIONLINT` can select an exact-version installed executable. The check
disables actionlint's optional host-installed ShellCheck/Pyflakes integrations so
those unrelated tool versions do not silently change its meaning.

## Resource and evidence discipline

Profiles reuse `build/`; reconfigure before switching instrumentation. Do not run
different profiles concurrently in that tree. Compilation is limited to three
jobs, CTest concurrency is bounded and tests have timeouts. Worker budgets inside
the database remain separately bounded by its API contract. Test timeouts bound
the campaign's wait, not database-operation worst-case execution time.

macOS is the current optimization and verification priority. Platform extraction
and future native specializations follow the [platform model](../spec/models/platform-boundary.md):
run the common VFS owner/transfer tests, native admission checks, exact snapshot
oracles and relevant fault campaign on the selected target. Compare specialized
kernels with the portable reference before retaining a performance result.
A cross-architecture configuration or a passing
lexical dependency guard do not establish execution or durability qualification.

Record the source revision/working-tree hashes, OS, compiler, SDK and tool versions,
selected profile, commands and diagnostics. Retain concise logs, reports and useful
failure artifacts rather than complete build trees. Scheduled CI configurations
and local successful checks do not establish that hosted jobs have run; check the
actual run result before claiming hosted verification.

The profile runner writes a companion `.command` file for each step log. Run it
with `sh` to repeat the recorded arguments from the original checkout directory.
Replay uses the tools, files and environment available at the time you run it.

The [build guide](building.md) describes raw CMake commands and installed-package
checks. [Generated status](../status.md) and the
[project record](../../engineering/project.json) retain requirement and gate scope.
