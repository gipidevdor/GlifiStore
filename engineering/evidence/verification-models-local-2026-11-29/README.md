# Local layered verification and operational-model campaign

Date: 2026-11-29. This is local macOS arm64 evidence for the current prototype.
It establishes no complete-product acceptance, SQL:2023 conformance, physical
durability qualification, assigned DAL, MC/DC or formal correctness proof.
All release and full-product gates remain open.

`SOURCE_SHA256SUMS` identifies the final working-tree inputs, including uncommitted
changes; the base commit in `environment.log` alone does not identify them.
`SHA256SUMS` covers retained campaign artifacts. Earlier campaigns remain historical.

## Executed profiles

| Profile / control | Local outcome and scope |
| --- | --- |
| `scripts/dev.sh check` | 20/20 Debug quick-labelled tests; final test phase 1.78 seconds, excluding configuration/build/prerequisites |
| `scripts/dev.sh verify` | 21/21 ASan/UBSan tests, including deterministic properties; installed CMake consumer 1/1 |
| `scripts/dev.sh races` | 4/4 targeted TSan suites; unrelated tool/parser suites and package installation not repeated |
| `scripts/dev.sh analyze` | Scoped clang-tidy checks passed for 12 production translation units; tools/tests are outside this analyzer scope |
| `scripts/dev.sh fuzz` | SQL and catalog harnesses each completed 10,000 runs under ASan/UBSan; no violated invariant or sanitizer failure observed |
| `scripts/dev.sh coverage` | 21/21 tests; 15 isolated executable reports without merge/export/report diagnostics; CLI explicitly `not_executed` in this campaign |
| Public header compilation | 16 current public headers compiled independently in the full native builds |
| Formatting/workflows/metadata | Pinned clang-format 21.1.8, pinned actionlint 1.7.12 and assurance validation passed |

Compilation is limited to three jobs. Tests use two jobs except the targeted
TSan selection, which uses one. Profile subprocesses and tests have explicit
timeouts. Fuzzing caps input at 4 KiB, runs at 10,000 per harness, fuzzer time at
20 seconds, per-input time at 2 seconds and RSS at 512 MiB. These are campaign
controls, not worst-case execution-time or exhaustive-coverage guarantees.

The property suite records its fixed seed in output. It exercises 2,048 codec
cases, 4,096 arithmetic pairs, 4,096 Decimal pairs, 512 arbitrary SQL inputs plus
bounded seed mutations, and six relational models across storage/worker modes.
It supplies independent bounded oracles, not full SQL-standard equivalence.

## Toolchains and compiler transitions

Core, quick, ASan/UBSan, TSan and coverage used native Apple clang 21.0.0 with the
matching LLVM coverage/profile tools. Static analysis used installed LLVM 23
clang-tidy against the native compilation database. See `environment.log`.

Apple's installed compiler lacked `libclang_rt.fuzzer_osx.a`; the first fuzz build
failed, retained in `fuzz-apple-runtime-missing.log`. The final harnesses used the
complete installed Homebrew LLVM 23.1.5 compiler/runtime:

```sh
GLIFISTORE_FUZZ_CXX=/opt/homebrew/opt/llvm/bin/clang++ scripts/dev.sh fuzz
```

The configuration now requires a real libFuzzer/ASan/UBSan link probe. Runtime
archives from different compiler versions were not manually combined. Compiler
selection changes regenerate CMake cache/object state in the same build tree.
The final `CXX=/usr/bin/c++ scripts/dev.sh check` exercised this transition while
preserving Ninja; logs and tool caches survived the transition. Custom cache
settings outside the supported presets may need explicit reapplication.

## Incremental and negative controls

- `incremental-noop.log` records a warm Ninja build with no work to do.
- A temporary additional production source containing a forbidden raw allocation
  invalidated the source inventory and failed the policy target. Removing it
  invalidated the inventory again and restored success. The fixture was removed;
  `incremental-negative.log` and `incremental-recovered.log` retain the outcomes.
- API probe results are reused only with the recorded compiler/header/probe
  fingerprint. The final fresh compiler transition reran the positive API probe
  and required negative ignored-result compilation.
- `analyze-dependency-graph.log` confirms `.clang-tidy` is an object dependency,
  so changing analyzer rules invalidates affected production compilations.
  The earlier dry-run-only log is not used as proof that analysis executed.
- Unknown profile, empty filtered test selection, incompatible instrumentation
  modes and an unsupported static-analysis generator were rejected. Their
  `negative-*.log` files are expected failures, not failed positive campaigns.
- The workflow helper rejected an explicit wrong executable and a corrupt cached
  archive before workflow execution. Positive native arm64 archive verification
  and offline reuse were exercised; x86_64 archive execution was not exercised.

These checks rely on ordinary build-system dependency metadata and trusted owned
inputs. They are not an adversarial source-snapshot or qualified-tool proof.

## Coverage correction and interpretation

The initial global profile merge returned process status zero but emitted
`44 functions have mismatched data`. Review rejected those metrics. Cross-binary
counter/profile identities, including inline functions and separate `main`
functions, must not be combined as if they belonged to one executable.
`coverage-rejected-global.log` retains that diagnostic; its percentage is not an
accepted baseline.

The corrective state/transition contract was specified before its implementation.
CTest now directs profiles into an executable-specific directory, with an
unassigned fallback that must remain empty. Each binary is merged and reported
separately; any merge/export/report diagnostic invalidates the campaign.
The final [coverage index](coverage/summary.txt) lists 15 measured executables and
one unexecuted CLI. JSON/text summaries and empty diagnostic logs are retained
under `coverage/reports/`. Overlapping source/header reports are **not additive**:
there is no combined percentage, global denominator or acceptance threshold.
Only mapped owned production code is reported; uninstantiated/unmapped paths
remain outside that denominator. Raw profiles and `.profdata` files are regenerable
and are not retained as deliverables.

## Operational modelling and review

The [component inventory](../../../docs/spec/operational-model-v1.md) links the
engine/concurrency, storage/foundation and frontend/tooling models. The baseline
was reconstructed from source and is explicitly descriptive. Subsequent behaviour
must be modelled/reviewed before coding; this process rule does not retroactively
establish prior verified development.

Reviews separated control/data state, orthogonal modes, checked guards, caller
preconditions, observable outcomes and exceptional paths. They corrected the
file-mode guard on persistence acknowledgement and the refinement obligation to
admit internal/stuttering steps with initial-state correspondence. Important source
distinctions include file poison versus transaction activity, provisional private
generation changes on known rejection, dirty-clear versus synchronization, and
private executor failure versus transaction-level statement atomicity.

Initialization, invariant preservation, representation correctness, weak simulation,
weak-memory reasoning and liveness are stated obligations. No executable model
checker, inductive proof, exhaustive state exploration or qualified independent
verification was supplied. Native tests are witnesses, not proofs of those obligations.

## Remaining limits and cleanup

Hosted workflows were configured and statically checked, not executed by this
local campaign. Complete allocation/I/O fault matrices, formal model-to-code
correspondence, all concurrency schedules, platform durability and full product
features remain open. No external performance comparison was performed.

The campaign reused one build tree. Temporary negative fixtures were removed;
regenerable builds, generated corpus growth, raw profiles and redundant downloaded
tool copies are removed after retaining these reports. Active installed toolchains,
dependencies, user files and useful verification evidence are preserved.
