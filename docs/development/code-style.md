# C++23 code style

Use ISO C++23 for the engine, grammar compiler, assurance tool and tests. CMake is
build configuration; the optional shell wrapper only invokes CMake and CTest.
There are no Python, Rust or C bindings in this project baseline.

The mandatory native beautifier is **clang-format**, with the exact version in
[`.clang-format-version`](../../.clang-format-version) and the root
[`.clang-format`](../../.clang-format) as its layout authority. Another formatter
or a different clang-format release cannot substitute for this gate. The style
uses an LLVM baseline, four-space indentation, a 110-column limit, deterministic
include ordering and LF endings. Its parser mode does not change the C++23 language
contract. Use braces around control flow, descriptive snake_case functions and
variables, PascalCase types and explicit units. Include headers directly.

Follow the [mandatory C++23 policy](cpp23-policy.md), including its automated
checks and explicit review obligations. Use RAII, standard containers and explicit
value/view ownership. Avoid raw owning
`new`/`delete`, unchecked size arithmetic and persisted struct casts. Public fallible
operations return `Result<T>`; document ambiguous commit outcomes and snapshot
lifetimes. A returned I/O error must not be advertised as proof of rollback.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
```

Run both commands before building or submitting a change. `format` explicitly
rewrites admitted source files; `format-check` checks without changing them.
Normal builds, explicit owned target builds and the verification profiles require
the check. A missing/wrong formatter, malformed configuration or unformatted owned
source prevents success; the build does not repair it or download tools.

The source inventory includes tracked and untracked native files under `include`,
`src`, `tests`, `tools`, `cli`, `examples`, `benchmarks` and `fuzzing`. Generated
build/dependency output, retained evidence and the vendored SQL logic corpus are
excluded. Set `CLANG_FORMAT` to select the pinned executable; an explicit invalid
selection is an error. CI supplies and checks the pinned tool in every native
verification profile. Installed-package consumers do not inherit this repository
tool requirement.

Every owned native source must start with the two SPDX line comments specified
in `AGENTS.md`. Both formatting modes check their presence, order and syntax
before invoking clang-format. Add or correct a rejected notice explicitly.

Do not add `.clang-format-ignore` exemptions. The gate rejects ignore entries in
owned source trees, the checkout root or its parent directories because the tool
can otherwise silently skip a file. Parent configuration is reported, never removed
or edited by the gate. Nested style files cannot override the root style.

See the [formatting-gate model](../spec/models/native-formatting-gate.md) for
inventory, failure and ownership boundaries. Formatting establishes layout
conformance; it does not prove semantics or qualify the tool. Keep mechanical
formatting separate from behavioral changes when practical.
