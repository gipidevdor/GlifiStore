# C++23 code style

Use ISO C++23 for the engine, grammar compiler, assurance tool and tests. CMake is
build configuration; the optional shell wrapper only invokes CMake and CTest.
There are no Python, Rust or C bindings in this project baseline.

`.clang-format` is the layout authority and `.clang-format-version` pins the exact
tool. Use four spaces, braces around control flow, descriptive snake_case functions
and variables, PascalCase types and explicit units. Include headers directly.

Follow the [mandatory C++23 policy](cpp23-policy.md), including its automated
checks and explicit review obligations. Use RAII, standard containers and explicit value/view ownership. Avoid raw owning
`new`/`delete`, unchecked size arithmetic and persisted struct casts. Public fallible
operations return `Result<T>`; document ambiguous commit outcomes and snapshot
lifetimes. A returned I/O error must not be advertised as proof of rollback.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
```

The CMake formatter scans current source files, including new untracked sources.
Set `CLANG_FORMAT` to select the pinned executable. Build output and `.tools` are
excluded. Keep mechanical formatting separate from behavioral changes when practical.
