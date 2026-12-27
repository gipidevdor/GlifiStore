# Repository foundation verification — 2026-11-29

Scope: contributor policies, GitHub templates and automation, CMake presets,
installed-package verification and the standalone C++23 example. Requirement:
`GFS-REPO-001`. The database implementation and its persistence, commit, snapshot
and recovery contracts are unchanged. No assurance gate is closed by this work.

## Configuration

- macOS 27.2.1 (26B131), arm64.
- Apple clang 21.0.0 (clang-2100.4.1.1), C++23.
- CMake 4.5.0, default Unix Makefiles generator, three build jobs.
- One reusable `build/` tree, first Debug with ASan/UBSan, then Release.
- clang-format 21.1.8, 36 native sources including the standalone example.
- actionlint 1.7.12; Python 3 with PyYAML 6.0.2 used for one-off static inspection,
  not as a project runtime or build dependency.

## Commands and results

The following commands ran from the repository root. `ctest --preset sanitizers`
selects Debug; `ctest --preset release` selects Release. The test scratch directory
was confined to the reusable build tree.

```sh
cmake --list-presets=all
cmake --preset sanitizers
cmake --build --preset sanitizers
scripts/dev.sh format
scripts/dev.sh format-check
GLIFISTORE_TEST_DIRECTORY="$PWD/build/test-databases" \
  ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --preset sanitizers --parallel 2
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
cmake --preset release
cmake --build --preset release
GLIFISTORE_TEST_DIRECTORY="$PWD/build/test-databases" \
  ctest --preset release --parallel 2
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
actionlint -oneline .github/workflows/native.yml
git diff --check
build/glifistore_assurance . --write-generated
build/glifistore_assurance .
```

Both builds succeeded. Debug with sanitizers passed **11/11 native suites** in
2.32 seconds with no ASan/UBSan report; Release passed **11/11** in 0.71 seconds.
The installed CMake package passed **1/1 standalone consumer check** in each
configuration. The example verifies two typed inserts, a committed transaction
and the expected count and sum. Each successful smoke invocation removed its own
temporary install/consumer workspace.

Preset parsing, native formatting, workflow lint, YAML/JSON parsing, issue-form
structure and relative Markdown link checks passed. A separate read-only review
found no material inconsistencies in the added guides or configuration. This is
ordinary engineering review, not an independent assurance verification claim.

The scope-specific security resolver found exactly the root `SECURITY.md` and
applied it to the engine path. GitHub private vulnerability reporting was enabled
and a subsequent API read returned `enabled: true`. Service settings are external
state and can change independently of this source record.

## Retained evidence

- [Sanitizer native tests](tests-sanitizers.log)
- [Sanitizer installed consumer](install-sanitizers.log)
- [Release configure](configure-release.log) and [build](build-release.log)
- [Release native tests](tests-release.log)
- [Release installed consumer](install-release.log)

`SOURCE_SHA256SUMS` identifies the repository inputs covered by this campaign;
`SHA256SUMS` identifies the retained log bytes and source manifest. The sanitizer
configure and full compile succeeded before log retention was enabled; their
success is recorded here, while test and consumer output is retained directly.
Regenerable build and test outputs are removed after retaining this evidence.

## Limits

These results cover this local macOS toolchain. Hosted GitHub Actions execution
is separate evidence; actionlint and YAML parsing do not prove runner execution.
Action SHAs were checked against their upstream repositories. Runner images,
formatter distribution and GitHub services remain external dependencies.

No stable API/ABI or on-disk compatibility promise, complete SQL implementation,
performance target, qualified durability, assigned DAL or certification follows
from these repository improvements. CODEOWNERS does not itself enforce branch
protection, and policy files cannot guarantee response times or reviewer availability.
