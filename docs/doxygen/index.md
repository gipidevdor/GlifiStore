# Documentation

GlifiStore is an embedded SQL database prototype for native macOS. Link the
C++23 library into your application or explore the same engine from the terminal.

## Get started

- [Build and install](https://github.com/gipidevdor/GlifiStore/blob/main/docs/development/building.md) — check the toolchain and link the CMake package.
- @ref usage_guide "First session" — create a table, commit a change and read it after reopening the file.
- @ref cpp_api "C++ API" — open a @ref glifistore::Database "Database", reuse a @ref glifistore::PreparedStatement "PreparedStatement" and commit a @ref glifistore::Transaction "Transaction".
- [SQL support](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/sql-conformance.md) — check the supported subset and known gaps.

## Understand the engine

- @ref runtime_architecture "Query execution" — follow a statement from parsing to an owned result.
- [Client contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md) — check lifetimes, transaction visibility and error handling.
- @ref database_schema "Tables and keys" — choose types, constraints and storage layouts.
- @ref storage_format "Storage and recovery" — understand the database file, its companion log and recovery on open.
- @ref architecture_book "Architecture book" — explore the design in six illustrated chapters.

## Check the evidence

Read the @ref performance "performance overview" and @ref performance_results "latest measurements"
alongside the [verification status](https://github.com/gipidevdor/GlifiStore/blob/main/docs/status.md).
Full SQL conformance and durability qualification remain open.
