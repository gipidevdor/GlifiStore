# Mandatory native formatting gate

- Status: **[I] implementation-derived**, refined from the prior contract reviewed
  on 2026-11-29 before implementation.
- Review scope: root review accepted FMT-1 through FMT-6 and unconditional checking
  as the strategy that avoids stale success stamps. Subsequent implementation
  review maps configuration/inventory guards before the external version probe,
  separate check/write paths and build/CTest dependencies to those obligations.
  Bounded witnesses are retained separately; complete refinement proof and hosted
  CI execution remain open.
- Extension review on 2026-11-29: include existing Objective-C++ `.mm` platform
  sources in the same exact-version, root-style and mandatory-check obligations.
  This extends inventory coverage without introducing a formatting-policy bypass.
- Ignore-policy refinement reviewed on 2026-11-29 before implementation: reject
  `.clang-format-ignore` in the checkout, its ancestors and owned inventory as
  specified below. An explicit root style alone does not prevent silent file
  exemptions; the reviewed guards preserve FMT-1 and FMT-2, including filesystem
  aliases of ignore names. Bounded witnesses do not prove complete correspondence.
- Source-notice refinement: validate the first two lines of each admitted file
  before invoking the formatter. This uses the existing owned inventory and
  rejects incorrect notices before either check or write can proceed.
- Requirements: GFS-CPP-POLICY-001, GFS-VERIFY-001, GFS-MODEL-001.
- Authority: [C++23 policy](../../development/cpp23-policy.md),
  [code style](../../development/code-style.md), `.clang-format` and
  `.clang-format-version`.
- Implementation: `scripts/format.cmake`, `cmake/Formatting.cmake`,
  `cmake/FormattingTests.cmake`, `CMakeLists.txt` and native CI workflows.

## States, modes and owners

Use `M=(Q,D,Sigma,->,Q0,Inv,Out)` from the
[operational-model discipline](../operational-model-v1.md).
`Q={requested,configuration,inventory,source-notices,tool-validation,checking,writing,accepted,rejected}` and
`Q0={requested}`. `D` owns the resolved repository/style paths, required formatter
version, selected executable, a sorted source-path inventory, child process status
and diagnostics. Source/configuration files and the formatter executable are
external inputs, borrowed for the invocation rather than owned or removed.

Modes are `check` and explicit `write`, invoked through the shell wrapper, CMake,
CTest or CI. Build and test gates always select `check`; only a deliberate
`scripts/dev.sh format` or equivalent explicit write request selects `write`.
Modes cannot change implicitly following a failed check. Formatting orchestration
uses CMake; owned database, compiler and native verification implementation remains
C++23. The build does not download or install a formatter.

An admitted invocation has a live checkout with readable style/version files,
known owned source roots and a selected executable that can be run. The external
input assumption is that another process does not edit or replace source files,
configuration or the executable during that invocation. A live checkout is not an
atomic snapshot; accepted verification campaigns identify immutable inputs.

## Inventory and configuration

The authoritative version is the exact value in `.clang-format-version`, initially
`21.1.8`. Missing, unreadable or malformed configuration is a failure. The selected
clang-format must report the required exact version; neither another patch release
nor an unrecognized version is accepted as a substitute. Explicit formatter
selection must not silently fall back to a different executable on failure.

The root `.clang-format` supplies the style for every checked source. Its LLVM
baseline, pinned parser mode and token-preserving settings are configuration
inputs, not instructions to compile the database in another C++ language version.
Nested configurations must not override that explicit root style.

No `.clang-format-ignore` entry is admitted in the resolved checkout root or any
ancestor up to and including the filesystem root. Walk that parent chain
explicitly, stopping when a directory is its own parent. Also reject an entry
named `.clang-format-ignore` anywhere within the owned roots below, except within
the excluded upstream corpus. Reject regular files, directories and symlinks
with that name, including dangling symlinks; do not attempt to interpret whether
their patterns would affect a particular source. Report the offending path.
Finish these ancestor and inventory checks before invoking the formatter, even
for its version probe. An ignore-policy rejection performs no source writes and
does not count as successful inventory or formatting. The gate neither removes
nor modifies ignore entries, including those owned by a parent workspace.

Inventory the owned roots `include`, `src`, `tests`, `tools`, `cli`, `examples`,
`benchmarks` and `fuzzing`. Include existing tracked and untracked native files
with extensions `.c`, `.cc`, `.cpp`, `.cxx`, `.h`, `.hh`, `.hpp`, `.hxx`, `.inl`,
`.ipp`, `.ixx`, `.cppm` and `.mm`. Sort and deduplicate discovered paths deterministically.
Exclude the vendored `tests/sql_logic/upstream` subtree and generated build,
dependency/toolchain and verification-fixture trees outside the owned roots.
Do not format retained evidence or upstream grammar/corpus inputs as native code.

Every admitted source path must belong to the resolved checkout and owned scope.
Discovery or path-resolution errors fail rather than silently omit a source.
Symlinks or other redirections must not permit write mode to modify a file outside
that scope; reject an input whose safe in-scope ownership cannot be established.
An unexpectedly empty inventory is an error rather than a successful empty check.

After inventory admission, visit the files in sorted order. The first two lines
must carry the GlifiStore contributors copyright and BSD-3-Clause SPDX notices
using native line comments, with a four-digit year or a nondecreasing range of
four-digit years. Match complete lines with LF or CRLF endings. Read at most
128 bytes per file, which includes both lines for every admitted notice. Reject
zero-size entries before opening them, including named pipes on the admitted
platform. A read failure or first invalid notice rejects the request before the
formatter probe or any writes. The gate checks year syntax and range order.
Review establishes which years apply and checks licenses for generated, upstream
and non-native inputs.

## Guarded transitions

| State / event | Guard and effect | Outcome and successor |
| --- | --- | --- |
| `requested -> configuration` | Admit only a known mode; read root style and required version; reject ignore entries in the checkout root and its explicit ancestor chain; resolve the selected executable without installation | Continue on valid inputs -> `inventory`; otherwise diagnostic/nonzero status -> `rejected`, without source writes or formatter invocation |
| `inventory` | Enumerate the complete owned scope, reject nested ignore entries outside the excluded upstream corpus, validate path containment, sort and deduplicate | Nonempty valid inventory -> `source-notices`; discovery or ignore-policy failure -> `rejected`, without source writes or formatter invocation |
| `source-notices` | Check bounded prefixes for the prescribed notices and valid year syntax | All files admitted -> `tool-validation`; first read or notice failure -> `rejected`, without source writes or formatter invocation |
| `tool-validation`, version probe | Run the executable with a finite timeout and check both completion status and exact version | Matching success -> `checking` or `writing`; missing/wrong/hung tool -> `rejected`, without source writes |
| `checking`, each source/batch | Invoke pinned clang-format with the explicit root style in dry-run/error mode; check process completion and status | Continue only on success; formatting differences, tool failure or timeout -> `rejected` |
| `checking`, inventory complete | Every admitted file passed the selected check | Emit checked count/version/mode; return zero -> `accepted` |
| `writing`, each source/batch | Invoke pinned clang-format in-place only for the explicit write request | Continue on success; tool/I/O failure or timeout -> `rejected`, with earlier successfully formatted files possibly changed |
| `writing`, inventory complete | Every selected formatter invocation succeeded | Emit processed count/version/mode; return zero -> `accepted`; a subsequent check supplies the review gate |
| Build request | The requested owned compile target depends on the mandatory formatting check | Only an accepted check admits its compilation; a rejected dependency prevents target success |
| CTest/CI request | The requested profile supplies the pinned formatter and actually executes the check | Missing execution, unavailable tool or nonzero check prevents profile success |

Write mode is not transactional: a later failure does not roll back earlier files,
and a killed formatter can leave a partially updated source. Review the diff and
rerun explicit formatting/checking after recovery. Check mode does not modify source
contents and must never repair a failure automatically.

## Invariants and composition

- **FMT-1:** a successful gate used the required exact formatter and root style,
  and checked every source in its admitted deterministic inventory. No admitted
  ignore entry can silently exempt a source from that check.
- **FMT-2:** ordinary builds, including explicit owned library/executable targets
  and `BUILD_TESTING=OFF`, cannot bypass the check by omitting an `ALL` quality
  target. There is no ordinary developer option or `.clang-format-ignore` file
  exemption that disables this requirement.
- **FMT-3:** dependency edges remain acyclic. The formatting gate invokes the
  external formatter and CMake orchestration; it cannot depend on a project
  executable whose own compilation depends on that same gate.
- **FMT-4:** a configuration, source-content, source-addition/removal or formatter
  selection/version change invalidates any reused successful check. A timestamp
  stamp alone is insufficient to establish identity after preserved-time edits.
  An unconditional check may satisfy this obligation without persistent success
  caching. Cache/stamp output is never runtime correctness evidence.
- **FMT-5:** write effects are limited to explicitly admitted owned source files.
  Check mode, rejected configuration and rejected inventory do not write sources.
- **FMT-6:** profile success requires actual execution on that profile's inputs.
  A formatter installed for another matrix job or a prior checkout is not a
  substitute for supplying the tool to the current job.
- **FMT-7:** admitted owned native files have checked SPDX notices at the start
  of the file. Neither mode creates or changes a notice on admission failure.

Project-owned normal, static-analysis, race, coverage, fuzz, optional benchmark and
native-tool targets are within the dependency obligation. Generated and vendored
inputs retain their separate provenance contracts. Installed downstream consumers
do not acquire a project formatter dependency merely by linking the package.

## Progress, limits and verification

Child-process invocations and the CTest formatting check require finite timeouts
and actionable diagnostics naming the failing tool or source. There is no retry
loop that changes version, skips a failed file or automatically switches to write
mode. Work and inventory memory scale with the finite discovered source set; no
process-wide CPU, wall-clock or memory guarantee follows. CI still has its normal
job timeout. Temporary fixtures and build/cache artifacts are removed at handoff.
Checking notices requires an observation of each of the `F` source files.
It adds at most `F` size queries and `128F` bytes of prefix reads, with one
constant-size prefix live at a time and no additional retained inventory.
Formatting separately reads the file bodies.

Required witnesses include a clean repository; deterministic write/check
idempotence; an unformatted owned file rejected without mutation; missing/wrong
formatter and invalid mode rejection; new untracked/header-extension discovery;
source removal and configuration/version changes; vendored exclusion and unsafe
path rejection; root, ancestor and nested-owned ignore entries rejected before
formatter invocation without mutation; ignore entries confined to the excluded
upstream corpus; complete notices with a year or range and rejection of missing,
misplaced or invalid notices without mutation; explicit-target and
testing-disabled build rejection; and CTest and CI profile execution. Negative
fixtures must be isolated from user sources.

Formatting is not SQL/database correctness, a semantic-equivalence proof, static
analysis, structural coverage or qualified assurance tooling. Token-preserving
configuration reduces an avoidable risk but does not prove semantic preservation.
Compiler checks, review, requirements-based tests and the remaining assurance
obligations continue independently. This model itself neither implements the gate
nor configures GitHub branch protection or proves that every possible developer
workflow obeys it.
