# Building and using GlifiStore

GlifiStore is an architectural prototype. These commands build and exercise its
current implementation; they do not establish platform qualification, release
acceptance or durability guarantees. See [verification status](../status.md).

## Requirements

- CMake 3.25 or later.
- A C++23 compiler and standard library with `std::expected`.
- A native build tool supported by CMake, such as Make or Ninja.
- The exact clang-format version in [`.clang-format-version`](../../.clang-format-version)
  for contribution checks; see [code style](code-style.md).

No external runtime library is required beyond the C++ runtime and operating
system APIs. macOS is the first complete functional target; passing a build on
another system does not close its native verification campaign.

Configuration checks the official SQL grammar bytes against `grammar/iso/manifest.json`
without downloading anything. The build runs the C++23 grammar auditor and verifies
that repeated reports match. The generated inventory is
`build/generated/sql-standard-audit.json`; this source audit does not make the
current SQL runtime conformant. See the [SQL contract](../spec/sql-conformance.md).

## Configure, build and test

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

To use AddressSanitizer and UndefinedBehaviorSanitizer on macOS or Linux with a
compatible Clang/GCC compiler and sanitizer runtime:

```sh
cmake --preset sanitizers
cmake --build --preset sanitizers
ctest --preset sanitizers
```

The sanitizer preset is unavailable on other host systems. Its presence is not a
claim that every compiler/runtime combination supports both sanitizers.

For local optimized experiments, use the `release` configure, build and test
presets. The name selects CMake's `Release` configuration; it does not identify
an accepted GlifiStore release or validate performance claims.

The equivalent explicit debug configuration remains supported:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DGLIFISTORE_SANITIZERS=OFF
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure --no-tests=error --timeout 60
```

Choose a compiler with `CXX` or `-DCMAKE_CXX_COMPILER=...` on the first configure.
Changing compiler or generator requires a separate build tree or removal of the
previous generated tree. `CMakeUserPresets.json` can hold local settings and
should remain untracked.

## Verify the installed CMake package

After building, run:

```sh
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

This installs the existing build into a generated directory inside that build
tree, configures the standalone [quickstart](../../examples/quickstart/main.cpp)
with `find_package(GlifiStore CONFIG REQUIRED)`, links `GlifiStore::Engine`, and
runs its CTest check. The example creates two in-memory invoices, commits a
transaction, and verifies the aggregate result. It checks each database error
and creates no database files.

Successful smoke runs remove their temporary installation and consumer build.
Failed runs retain the named workspace for diagnosis; remove that generated
workspace when it is no longer useful. For a multi-configuration generator,
pass the built configuration explicitly with `-DCONFIG=Debug` before `-P`.

The smoke helper reuses the original compiler, generator and relevant macOS
settings. Custom cross-compilation environments may need additional toolchain
settings and a target runner; this helper is intended for native execution.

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

The public entry point is `<glifistore/database.hpp>`. See the
[API and transaction contract](../spec/client-semantics-v1.md) before depending
on SQL behavior, snapshot lifetimes or persistence outcomes. API and file-format
stability are not promised by this prototype.
