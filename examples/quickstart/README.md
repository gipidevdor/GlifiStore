# C++23 quickstart

This standalone C++23 consumer uses the installed GlifiStore CMake package.
The [example](main.cpp) opens an independent `:memory:` database and stages
table creation and two parameterized inserts in one transaction. It commits,
then reads the completed `COUNT(*)` and `SUM(amount)` result using `query_pages`.

The example checks the result of each database operation. It checks the
first `next()` call for a batch before reading the two typed values. A
multi-page caller continues pulling until a successful empty optional
marks the end of the stream. See the [API ownership and failure contract](../../docs/spec/client-semantics-v1.md#ownership-and-failures).

The example prints one line.

```text
Invoices: 2, total: 50
```

After building GlifiStore, run the installed-package smoke check from the
repository root. Supply the actual configured build directory if it differs
from `build`.

```sh
cmake -DBUILD_DIR=build -P scripts/verify-install.cmake
```

For installation and manual consumer build commands, see the
[build guide](../../docs/development/building.md#use-the-package-in-an-application).
The consumer's [CMakeLists.txt](CMakeLists.txt) uses
`find_package(GlifiStore CONFIG REQUIRED)` and links `GlifiStore::Engine`.

For durable use, open a path such as `invoices.gsdb` and let GlifiStore
manage the companion `invoices.gsdb.wal` file. The same transaction and
result APIs apply. File locking, snapshot lifetime and indeterminate commit
outcomes follow the [transaction contract](../../docs/spec/client-semantics-v1.md#snapshots-and-commits)
and [V3 recovery specification](../../docs/spec/storage-v3.md).
