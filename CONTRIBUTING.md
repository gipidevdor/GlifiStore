# Contributing to GlifiStore

GlifiStore welcomes reproducible bug reports, documentation improvements and
focused contributions to its C++23 relational HTAP prototype. Read the
[architecture](docs/architecture.md), [roadmap](docs/roadmap.md),
[verification status](docs/status.md) and [engineering guidance](AGENTS.md) before
choosing work. The roadmap describes intended work; it does not claim that a
feature is implemented or qualified.

Participation follows the [code of conduct](CODE_OF_CONDUCT.md). Questions and
support requests follow [SUPPORT.md](SUPPORT.md). Report suspected vulnerabilities
through the process in [SECURITY.md](SECURITY.md).

## Before starting

- Search existing issues and pull requests for related work.
- Open an issue before a large feature, a new dependency or a contract change so
  the scope, acceptance criteria and engineering impact can be discussed.
- Small, self-contained documentation and bug fixes can go directly to a pull
  request. Describe the concrete problem and keep unrelated changes separate.
- Use bounded synthetic test data. Do not commit private databases, credentials,
  personal data, generated build output or redundant downloads.

## Build and verify

Use CMake 3.25 or newer, a C++23 compiler and standard library with
`std::expected`, and the exact clang-format version in
[.clang-format-version](.clang-format-version). The first complete functional
milestone targets macOS; a build on another platform is not platform qualification.

From the repository root:

```sh
scripts/dev.sh format
scripts/dev.sh format-check
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DGLIFISTORE_SANITIZERS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
build/glifistore_assurance .
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
git diff --check
```

The pinned clang-format beautifier is mandatory for owned native code. Normal and
explicit target builds check the current source inventory and fail if the formatter
is missing, its version differs from the pin, or source formatting is incorrect.
Build/test checks are read-only; run `scripts/dev.sh format` explicitly to repair
layout and review the diff. The build never downloads a formatter. Every native CI
profile supplies and runs the same gate. See the
[code style guide](docs/development/code-style.md) for its exact scope.

The sanitizer option enables AddressSanitizer and UndefinedBehaviorSanitizer on
supported non-MSVC toolchains. For another toolchain, record the configuration and
any checks that could not run. Reuse an existing compatible build tree. Set
`CLANG_FORMAT` to the pinned executable if it is not found automatically; see the
[code style guide](docs/development/code-style.md).
The [build guide](docs/development/building.md) also provides reusable presets and
explains the installed-package consumer check.

The assurance command validates traceability metadata and generated status. If an
intentional metadata change requires regeneration, run
`build/glifistore_assurance . --write-generated`, review `docs/status.md`, then run
the validator again. Metadata validation does not prove runtime correctness.

For a documentation-only change, check commands, links and claims against the
current implementation and specifications; still run the required formatting
commands. Explain which checks apply to the change in the pull request.

## Implementation and evidence

Before changing behaviour, write or update the component's
[operational model](docs/spec/operational-model-v1.md). Review states, mode changes,
guards, error postconditions, ownership and proof/test obligations before coding;
use the [component template](docs/spec/models/template.md). Separate source-derived
descriptions, proposed behaviour and properties actually supported by evidence.

Follow the [C++23 code style](docs/development/code-style.md) and
[mandatory engineering policy](docs/development/cpp23-policy.md), together with the
[assurance approach](docs/assurance.md):

- Keep a single catalog, transaction authority and persistence format.
- Use explicit ownership, RAII, checked arithmetic and little-endian codecs.
  Never serialize the memory layout of a C++ object.
- Return `[[nodiscard]] Result<T>` (`std::expected<T, Error>`) for recoverable
  operation failures. Inspect failures before accessing values; review explicit
  result discards. Infallible operations retain their value or void return types.
- Link meaningful behavior changes to requirements, specifications, tests,
  evidence and residual risks in `engineering/` and `docs/`.
- Add a regression test for a behavioral fix, with relevant normal, boundary and
  failure cases. Preserve useful failed attempts when they explain a fix.
- A persistence, commit, snapshot or recovery contract change requires an ADR and
  updated traceability. Discuss compatibility and ambiguous I/O outcomes explicitly.
  Use the [ADR template](docs/adr/template.md) to record the decision and its evidence.
- Do not present planned SQL, optimization, performance or durability as verified.
  No certification, assigned DAL or inherited assurance claim is established by
  this repository.

Record exact commands, platform, toolchain, outcomes and limitations for meaningful
verification evidence. Retain useful evidence; remove temporary databases and
regenerable artifacts that are no longer needed before handoff.

## Pull requests and review

Use a branch in your fork and submit a pull request to `main`. Give it a title that
describes the resulting change. In the description, explain the problem, resulting
behavior, linked issue or requirement, verification performed and material limits.
Use a draft while work is incomplete.

Maintainers review scope, correctness, contracts, ownership, tests and evidence.
Address review comments and keep checks passing before merge. Approval and release
decisions follow [GOVERNANCE.md](GOVERNANCE.md); a passing CI run alone is not
release acceptance. Review availability is best effort.

Contributions are submitted under the repository's [BSD 3-Clause license](LICENSE).
Only submit material you have the right to contribute. There is currently no
separate contributor license agreement or mandatory sign-off process.

Project credits are listed in [CONTRIBUTORS.md](CONTRIBUTORS.md). Include a credit
update with your contribution if you would like to be listed.
