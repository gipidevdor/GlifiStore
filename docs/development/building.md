# Building and using GlifiStore

Run the commands below from the repository root on macOS. To read or
[preview the documentation](#preview-the-runtime-guide-and-c-api), you can
skip the native build.

[Build and test](#configure-build-and-test) · [Try SQL](#use-the-cli) ·
[Install for C++](#use-the-package-in-an-application) ·
[Verify the package](#verify-the-installed-cmake-package)

## Requirements

- A Mac with a macOS SDK and a C++23 toolchain that provides `std::expected`.
- CMake 3.25 or later and a native build tool such as Make or Ninja.
- The exact **clang-format** version in [`.clang-format-version`](../../.clang-format-version).
  Every native target checks it, including builds with `BUILD_TESTING=OFF`.

If the pinned formatter is already on `PATH`, proceed to the build. To
use another location, export `CLANG_FORMAT` with the full executable path.
For a fresh checkout, this optional Python 3 setup installs the pinned tool
in a local environment that the [format check](../../scripts/format.cmake)
finds automatically.

```sh
python3 -m venv .tools/venv
.tools/venv/bin/python -m pip install "clang-format==$(cat .clang-format-version)"
scripts/dev.sh format-check
```

The check looks for `CLANG_FORMAT` first, then `.tools/venv/bin/clang-format`,
then `clang-format` on `PATH`. An invalid explicit selection stops the build.
See the [code style guide](code-style.md) for the formatting rules.
The database itself needs only the C++ runtime and Apple system APIs.

## Configure, build and test

For a development build, run all three commands in order.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

The presets share `build/` and limit compilation to three jobs. Reconfigure
before changing profiles. Run one profile at a time. Neither the build nor
the test command changes the configuration.

| Goal | Configure, build and test preset | Scope |
| --- | --- | --- |
| Develop | `debug` | Full native suite with Debug checks |
| Measure | `release` | Optimized code and the full native suite |
| Check memory and undefined behavior | `sanitizers` | Full suite with ASan and UBSan |
| Check races | `tsan` | `glifistore_race_checks` and tests labelled `concurrency` |

To switch from Debug to Release and build only the CLI and its dependencies,
run these two commands. The resulting build includes the installable library.

```sh
cmake --preset release
cmake --build --preset release --target glifistore
```

Run `cmake --build --preset release` before `ctest --preset release` to
build the full test suite. Use a compatible toolchain and runtime for each
sanitizer. TSan runs in a separate configuration from ASan and UBSan.
If a check cannot run, record the reason. See the
[verification profiles](verification.md) for quick checks,
analysis, coverage, fuzzing and the checks required for a contribution.
The [C++23 policy](cpp23-policy.md) also covers manual review.

Choose a compiler with `CXX` or `-DCMAKE_CXX_COMPILER=...` on the first
configure. Changing the compiler or generator requires a fresh build tree.
Keep local settings in an untracked `CMakeUserPresets.json`. To inspect
the exact profile settings, see [CMakePresets.json](../../CMakePresets.json).

## Use the CLI

Run `build/glifistore` to open a fresh in-memory database. Each line holds
one complete SQL statement or dot command, up to 1 MiB. This session creates
a table in autocommit mode and rolls back only the two inserts.

```sh
build/glifistore <<'SQL'
CREATE TABLE readings (id BIGINT PRIMARY KEY, amount BIGINT) STORAGE HYBRID;
.begin
INSERT INTO readings VALUES (1, 42), (2, 58);
SELECT COUNT(*), SUM(amount) FROM readings;
.rollback
SELECT COUNT(*) FROM readings;
SQL
```

The first query sees the private inserts and prints `2` and `100` separated
by a tab. The second prints `0`. Use `.commit` in place of `.rollback` to
keep the rows for the rest of the session. Use `.consolidate` outside a
transaction, `.help` to list commands and `.quit` to close the session.

A reported command error gives the session exit status 1 even if later
commands succeed. Exiting with an active transaction also returns 1 and
rolls back its private writes. See the [CLI session model](../spec/models/cli-session.md).

To keep data across processes, supply a file path. The
[first session](https://gipidevdor.github.io/GlifiStore/api/usage_guide.html)
covers commit, reopen and consolidation. Release all owners before moving a
database and keep both the main file and its `.wal` companion, even when
the log is empty. Follow the [recovery procedure](../spec/client-semantics-v1.md#restore-drill-and-reconciliation)
if the outcome of a commit is uncertain.

## Use the package in an application

After a full Debug build, install to a prefix you own and configure the
[standalone example](../../examples/quickstart/README.md) against it.

```sh
cmake --install build --config Debug --prefix "$PWD/build/local-install"
cmake -S examples/quickstart -B build/quickstart \
  -DCMAKE_PREFIX_PATH="$PWD/build/local-install" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/quickstart --config Debug --parallel 3
ctest --test-dir build/quickstart -C Debug --output-on-failure --no-tests=error
```

In your own [CMake project](../../examples/quickstart/CMakeLists.txt), use
`find_package(GlifiStore CONFIG REQUIRED)` and link `GlifiStore::Engine`.
Include `<glifistore/database.hpp>` and check each `Result<T>` before
accessing its value. The [example source](../../examples/quickstart/main.cpp)
binds two invoices, commits the transaction and reads one batch of the
aggregate result. The executable prints `Invoices: 2, total: 50`.

Use a compatible compiler and standard library for both builds. A sanitizer
build requires the matching runtime when linking and running the consumer.
The package also exports `GlifiStore::Foundation`, `GlifiStore::Grammar`
and `GlifiStore::Storage`. With `-DBUILD_SHARED_LIBS=ON`, keep the relative
layout of the installed CLI and libraries when moving the prefix.

API and file-format stability remain open for this prototype. Review the
[client contract](../spec/client-semantics-v1.md) for SQL behavior, snapshot
lifetimes and persistence outcomes.

## Verify the installed CMake package

For an automated smoke test, run this after building the CLI. You can skip
the manual installation above.

```sh
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

The check installs into a private directory under the build tree. It runs
the installed `glifistore --help`, configures the standalone example using
the original compiler, generator and macOS settings, then builds and tests
the consumer. The example uses an in-memory database.

The staged install requires relative executable, library and include paths.
It clears inherited `DESTDIR` and `CMAKE_INSTALL_MODE`. An ordinary
`cmake --install` can still use a configured absolute destination. For a
multi-configuration generator, pass the built configuration explicitly with
`-DCONFIG=Debug` before `-P`, adjusting the name to match the build.
A successful check removes its workspace. A failure reports the path for
diagnosis. Remove that workspace when the investigation is complete.

## Preview the runtime guide and C++ API

For a local preview, use CMake 3.25 or later, Doxygen and Graphviz. With
Homebrew, install the two documentation tools and run the Pages build.

```sh
brew install doxygen graphviz
cmake -P scripts/build-pages.cmake
open build/pages/index.html
```

| Generated file under `build/pages/` | Contents |
| --- | --- |
| `index.html` | Product overview and first query |
| `llms.txt` | Plain-text index of selected documentation |
| `api/index.html` | Guides, architecture book and public C++ reference |
| `api/usage_guide.html` | File-backed SQL session and the installed-package example |
| `api/performance.html` | Performance baseline and priorities |
| `api/performance_results.html` | Latest retained comparison report and evidence links |

Graphviz renders the [diagram sources](../doxygen/diagrams/) as SVG.
Doxygen treats documentation warnings as errors. The publisher checks a
complete candidate before replacing `build/pages/`. A reported generation
failure leaves the previous site in place. See the
[publication guide](github-publication.md) for the workflow and restoration
sequence.

## Native targets and optimization policy

Native macOS is the only admitted operating system. The build runs the
grammar compiler and auditor locally, so it rejects cross-compilation.
CMake checks the selected SDK and compiler target. The private file layer
uses the Darwin backend. Simulators, Catalyst and other Apple operating
systems remain outside this build. See [ADR 0029](../adr/0029-apple-only-product.md)
and the [target admission model](../spec/models/apple-only-admission.md).

For an explicit target, set `CMAKE_OSX_ARCHITECTURES`, `CMAKE_OSX_SYSROOT`
and `CMAKE_OSX_DEPLOYMENT_TARGET` through CMake, a toolchain or local
presets. The defaults add no `-march=native`, fixed Apple CPU or fast-math
options. Retained execution evidence covers macOS arm64. Intel macOS needs a
separate campaign. Optimized defaults require reference equivalence and
native measurements. See the [macOS optimization guide](macos-optimization.md)
for CPU kernels and opt-in Metal experiments.

Configuration checks the official SQL grammar bytes against
[`manifest.json`](../../grammar/iso/manifest.json) without downloading them.
The full build runs the C++23 grammar auditor, checks that repeated reports
match and writes `build/generated/sql-standard-audit.json`. See the
[SQL contract](../spec/sql-conformance.md) for runtime conformance limits and
the [verification status](../status.md) for open qualification, release and
durability work.
