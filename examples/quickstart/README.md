# C++23 quickstart

This standalone consumer uses the installed GlifiStore CMake package. It opens
an in-memory database, inserts two invoices with typed parameters inside a
transaction, commits, and checks `COUNT` and `SUM`. Each database operation has
explicit error handling. No persistent files are created.

Expected output:

```text
Invoices: 2, total: 50
```

After building GlifiStore, run the complete package smoke check from the
repository root:

```sh
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

For installation and manual consumer build commands, see the
[build guide](../../docs/development/building.md#use-the-package-in-an-application).
The consumer's [CMakeLists.txt](CMakeLists.txt) uses
`find_package(GlifiStore CONFIG REQUIRED)` and links `GlifiStore::Engine`.

This example exercises the architectural prototype. Read the
[API and transaction contract](../../docs/spec/client-semantics-v1.md) before
depending on SQL compatibility or persistence behavior.
