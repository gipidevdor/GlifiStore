# Mandatory native formatting gate

The reviewed prior model is [native-formatting-gate.md](../../../docs/spec/models/native-formatting-gate.md).
The native ASan/UBSan build and all **40 CTest entries** passed at immutable source
`5f30a9300c49d8e959582af46eedc56b425b400e`. Final gate source
`1afbcf889e1e0c1dd04c695e63df65e1f1b8bf26` adds strict C++23 regression
fixtures and closes silent ignore exemptions. Its native build, formatter CTest
entries and explicit write/check commands passed again. A Git comparison confirms
that native runtime sources are identical between these revisions.
[Final source hashes](SOURCE_SHA256SUMS) · [Final gate tests](gate-final-ctest.log)

The retained logs record commands and outcomes; trailing spaces are normalized. This is local correctness/tooling
evidence, not a benchmark campaign, qualified tooling or a hosted CI result.

## Configuration and positive checks

Native Apple Clang 21.0.0, C++23, Debug ASan/UBSan, fatal sanitizer settings,
CMake 4.5.0 and Ninja on macOS 27.2.1 arm64. SQLite comparison/reference were OFF.
The exact external formatter was clang-format 21.1.8; both explicit write and
read-only check passed on 77 owned native files without a tracked source diff.
The default build passed. Full CTest passed 40/40; no runtime source was changed
by this task. [Environment](environment.log), [build](build.log), [tests](ctest.log)

```sh
CLANG_FORMAT=<pinned-executable> scripts/dev.sh format
CLANG_FORMAT=<pinned-executable> scripts/dev.sh format-check
cmake -S <source> -B <source>/build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DBUILD_TESTING=ON \
  -DGLIFISTORE_SANITIZERS=ON -DGLIFISTORE_SQLITE_COMPARISON=OFF \
  -DGLIFISTORE_SQLITE_REFERENCE=OFF
cmake --build <source>/build --parallel 3
ctest --test-dir <source>/build --output-on-failure --no-tests=error --parallel 2
```

All formatter invocations set `PYTHONDONTWRITEBYTECODE=1`. The isolated harness
uses the real CMake module/script, exact formatter and a disposable native C++23
project with `BUILD_TESTING=OFF`. It verifies rejection before compilation,
explicit write repair, preserved-timestamp edits, addition/removal of untracked
headers, every admitted extension, root-style precedence, invalid/missing tools,
malformed pins/modes/configuration, source/configuration symlinks and vendored
exclusion. Root, ancestor and nested ignore files, an ignore directory, a dangling
ignore symlink and a filesystem case alias reject check/write before tool probing,
including when the selected formatter is unavailable. Ignore entries confined to
excluded vendor input remain untouched. [Final regression](gate-final-ctest.log)

## Actual-project negative witnesses and boundaries

An untracked, malformed `src/format_gate_negative.hxx` blocked the actual default
build and explicit `glifistore_foundation` target. The same explicit target
rejected it after configuring `BUILD_TESTING=OFF`. Source bytes were unchanged
by these checks; removing the negative fixture restored a passing target build.
The temporary file was removed and the immutable worktree was clean.

A filtered `ctest -R '^foundation$'` automatically ran `native_format`. With
the malformed header present, the fixture failed and foundation was marked
`Not Run`; with clean inputs both entries passed.
[Positive fixture](filtered-ctest.log),
[negative fixture](actual-filtered-ctest-rejection.log),
[explicit build](actual-explicit-rejection.log),
[default build](actual-default-rejection.log),
[testing disabled](actual-testing-off-rejection.log)

The installed-package consumer built and passed its smoke test with
`CLANG_FORMAT` deliberately set to a nonexistent executable, demonstrating no
repository formatter dependency in the exported package.
[Consumer](consumer-without-formatter.log)

Pinned actionlint 1.7.12 accepted the workflow definitions. Every native/extended
matrix job now installs and checks the exact formatter. Those hosted jobs were not
executed as part of this local evidence. [Workflow check](workflow-check.log)

The gate checks layout, not semantics or database correctness. Its live-input
assumption excludes concurrent edits during a single invocation. Complete model
refinement, tool qualification, platform durability and release gates remain open.
Temporary worktrees, generated binaries, test databases and caches are removed
after retaining these logs; no benchmark campaign is added or evicted.

Cleanup removed the private checkout/build and its temporary logs (240.8 MiB allocated), plus 4 KiB of regenerable formatter bytecode. Active toolchains and native test/benchmark sources were preserved. [Cleanup](cleanup.log)
