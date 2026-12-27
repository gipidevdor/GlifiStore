# Building and using GlifiStore

GlifiStore is an architectural prototype. These commands build and exercise its
current implementation; they do not establish platform qualification, release
acceptance or durability guarantees. See [verification status](../status.md).

## Requirements

- A Mac running macOS with the selected compiler/SDK available.
- CMake 3.25 or later.
- A C++23 compiler and standard library with `std::expected`.
- A native build tool supported by CMake, such as Make or Ninja.
- The exact clang-format version in [`.clang-format-version`](../../.clang-format-version)
  for all native builds, including an explicit target build and
  `BUILD_TESTING=OFF`. See [how to select the formatter](code-style.md).

No external runtime library is required beyond the C++ runtime and Apple system
APIs. GlifiStore is Apple-only. Native macOS is the currently admitted OS;
non-Apple builds reject at configuration and compiler-target guards.

## Native targets and optimization policy

Retained native execution evidence is from macOS arm64; Intel macOS needs its own
campaign. ARM64/x86_64 are instruction sets, distinct from operating systems.
CMake reports macOS (`Darwin`) and its single Darwin file backend, then checks
agreement with the real compiler/SDK target. Other Apple OS families, simulators
and Catalyst reject until their explicit host-tool and runtime contracts exist.

The private VFS owns one Darwin backend by value. SQL, transactions and checked
persisted bytes retain one common C++23 contract. See
[ADR 0029](../adr/0029-apple-only-product.md) and the
[Apple-only admission model](../spec/models/apple-only-admission.md).

Native builds are currently required because the grammar compiler and auditor
execute during the build. CMake cross-compiling configurations reject until a
reviewed host-tool bootstrap/target-runner contract is implemented. Selecting an
architecture, SDK or universal build does not establish native execution support
or qualification for those outputs.

Use explicit `CMAKE_OSX_ARCHITECTURES`, `CMAKE_OSX_SYSROOT` and
`CMAKE_OSX_DEPLOYMENT_TARGET` settings when selecting a macOS target, through CMake,
the toolchain or untracked user presets. Values must match the intended supported
target and available SDK; the project does not choose a minimum deployment OS or
processor model from the developer's machine. Defaults add no `-march=native`,
fixed Apple CPU or fast-math tuning. Portable-reference equivalence and retained
native performance evidence are required before enabling an optimized default.
See the [macOS optimization guide](macos-optimization.md) for the macOS arm64
paths and options for building the local Metal and CPU benchmarks.

Configuration checks the official SQL grammar bytes against `grammar/iso/manifest.json`
without downloading anything. The build runs the C++23 grammar auditor and verifies
that repeated reports match. The generated inventory is
`build/generated/sql-standard-audit.json`; this source audit does not make the
current SQL runtime conformant. See the [SQL contract](../spec/sql-conformance.md).

## Configure, build and test

The [verification profiles](verification.md) provide coordinated commands for
quick checks, sanitizer tests, race detection, static analysis, coverage and
bounded fuzzing. They reconfigure the shared tree before using it; the raw CMake
presets below remain available for individual steps.

Run from the repository root:

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

The presets use the local compiler and CMake's normal generator selection. They
reuse `build/` and limit build parallelism to three jobs. Reconfigure before
switching presets, and do not run different presets concurrently in that tree.
Build and test preset names do not reconfigure the tree automatically.

To use AddressSanitizer and UndefinedBehaviorSanitizer on macOS with a
compatible compiler and sanitizer runtime:

```sh
cmake --preset sanitizers
cmake --build --preset sanitizers
ctest --preset sanitizers
```

The sanitizer preset is unavailable on other host systems. Its presence is not a
claim that every compiler/runtime combination supports both sanitizers.

Use the separate ThreadSanitizer configuration for a race-detection campaign on a
compatible macOS compiler and runtime:

```sh
cmake --preset tsan
cmake --build --preset tsan
ctest --preset tsan
```

Reconfigure the shared build tree when switching between `sanitizers` and `tsan`.
The `tsan` build/test presets use `glifistore_race_checks` and select CTest's
`concurrency` label. The full suite runs in the sanitizer profile. Public-header compile
checks and source-policy checks remain mandatory in a normal full build.
ASan/UBSan and ThreadSanitizer cannot be enabled together in this project. A runtime
that cannot execute the tests is a campaign limitation, not a passing race check.
Retain the toolchain, commands, diagnostics and exercised schedules as evidence;
a successful run does not prove freedom from races under every interleaving.

Contributions must also satisfy the [mandatory C++23 policy](cpp23-policy.md).
Its scoped source checker supplements compiler/sanitizer and ownership review;
it does not establish semantic correctness merely by accepting source text.

For local optimized experiments, use the `release` configure, build and test
presets. The name selects CMake's `Release` configuration; it does not identify
an accepted GlifiStore release or validate performance claims.

The equivalent explicit debug configuration remains supported:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DGLIFISTORE_SANITIZERS=OFF -DGLIFISTORE_THREAD_SANITIZER=OFF
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure --no-tests=error --timeout 60
```

Choose a compiler with `CXX` or `-DCMAKE_CXX_COMPILER=...` on the first configure.
Changing compiler or generator requires a separate build tree or removal of the
previous generated tree. `CMakeUserPresets.json` can hold local settings and
should remain untracked.

## Preview the runtime guide and C++ API

Install Doxygen and Graphviz for the documentation build. Generate the same site
used by the Pages workflow from the repository root.

```sh
brew install doxygen graphviz
cmake -P scripts/build-pages.cmake
open build/pages/index.html
```

The runtime, catalog, commit and file-layout diagrams are rendered as SVGs during
the build. Their sources are in [`docs/doxygen/diagrams`](../doxygen/diagrams).
Doxygen reports broken references and invalid documentation commands as build
errors. The generated site includes the [first session](../doxygen/using-glifistore.md),
architecture, schema and recovery guides, a [Performance guide](../doxygen/performance.md),
and a C++ reference grouped by API area.
The first session includes a V3 CLI example and the source used by the installed-package
smoke test. Open `build/pages/api/index.html` to go directly to the guides and API.
Open `build/pages/api/performance.html` for the performance baseline and optimization
priorities, or `build/pages/api/performance_results.html` for the complete retained
comparison report and its evidence links.
The publisher validates a complete candidate before replacing `build/pages`.
A reported failure during generation preserves the previous site and removes
the candidate workspace. See the [publication guide](github-publication.md)
for the replacement and restoration sequence.

## Use the CLI

Run `build/glifistore` for an in-memory session or give it a database path.
The [first session](../doxygen/using-glifistore.md) shows a file-backed transaction,
its private read, a fresh-process reopen, and how to interpret failures.
Enter one SQL statement per line. Use `.begin`, `.commit` and `.rollback` for
explicit transactions, `.consolidate` outside a transaction, and `.quit` to exit.
`.help` lists the commands. SQL normally runs in autocommit mode.

```sh
build/glifistore demo.gsdb <<'SQL'
CREATE TABLE invoice (id BIGINT PRIMARY KEY, amount BIGINT) STORAGE HYBRID;
.begin
INSERT INTO invoice VALUES (1, 120), (2, 75);
.commit
SELECT COUNT(*), SUM(amount) FROM invoice;
SQL
```

The example prints `2` and `195`, separated by a tab. Input lines may contain up
to 1 MiB. An error gives the session exit status 1, even if a later command
succeeds. Exiting with an active transaction rolls back its private writes and
returns status 1. See the [CLI session model](../spec/models/cli-session.md).

## Verify the installed CMake package

After building, run:

```sh
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

This installs the existing build into a generated directory inside that build
tree and launches the installed `glifistore --help`. It then configures the
standalone [quickstart](../../examples/quickstart/main.cpp)
with `find_package(GlifiStore CONFIG REQUIRED)`, links `GlifiStore::Engine`, and
runs its CTest check. The example creates two in-memory invoices, commits a
transaction, and verifies the aggregate result. It checks each database error
and creates no database files.

The smoke check uses the layout generated at configuration and requires the
executable, library, and include directories to stay relative to its temporary
prefix. It clears inherited `DESTDIR` and `CMAKE_INSTALL_MODE` for the staged
install. An ordinary `cmake --install` can still use a configured absolute
destination.

Successful smoke runs remove their temporary installation and consumer build.
Failed runs retain the named workspace for diagnosis; remove that generated
workspace when it is no longer useful. For a multi-configuration generator,
pass the built configuration explicitly with `-DCONFIG=Debug` before `-P`.

The smoke helper reuses the original compiler, generator and relevant macOS
settings and runs the consumer natively. It supplies no cross-compilation bootstrap
or target emulator; the current project rejects cross-compiling configurations.

## Use the package in an application

Install to a prefix you own, then configure the example against it:

```sh
cmake --install build --config Debug --prefix "$PWD/build/local-install"
cmake -S examples/quickstart -B build/quickstart \
  -DCMAKE_PREFIX_PATH="$PWD/build/local-install" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/quickstart --config Debug --parallel 3
ctest --test-dir build/quickstart -C Debug --output-on-failure --no-tests=error
```

Use the same compatible compiler and standard library for the installed package
and your application. Sanitizer builds also require the corresponding sanitizer
runtime when linking and running the consumer. The package currently exports
`GlifiStore::Foundation`, `GlifiStore::Grammar`, `GlifiStore::Storage` and
`GlifiStore::Engine`.

With `-DBUILD_SHARED_LIBS=ON`, relative installation
directories keep the installed CLI and shared libraries usable after changing
the installation prefix. Keep the executable and library layout together when
moving the installed files.

The public entry point is `<glifistore/database.hpp>`. See the
[API and transaction contract](../spec/client-semantics-v1.md) before depending
on SQL behavior, snapshot lifetimes or persistence outcomes. API and file-format
stability are not promised by this prototype.
