# Mandatory C++23 engineering policy

This policy applies to owned engine code, public headers, native build tools,
CLI, examples and tests. Contributions must satisfy the applicable rules and
their automated gates. A passing gate establishes only the property that gate
actually checks. This policy does not establish certification, complete SQL
conformance, freedom from defects or a universal behavioral guarantee.

## Language and errors

Use ISO C++23, with language extensions disabled, and CMake 3.25 or later. The
compiler and standard library must support `std::expected`; a configuration
probe compiles the actual public API. Own implementation and test programs are
C++23. CMake and the development shell wrapper orchestrate those programs.
The opt-in macOS Metal bridge uses Objective-C++ with C++23 and ARC inside
`src/platform/` to call the SDK. Its callers and test programs use C++23.

Recoverable engine and public API failures must use `[[nodiscard]] Result<T>`, which is
exactly `std::expected<T, glifistore::Error>`. Return `std::unexpected(Error{...})`
for failure. Check the result before dereferencing it or reading its value.
Propagate an error with its code and relevant context; do not silently convert
failure into an empty collection, a default value or success. `Result<void>` is
the channel for a fallible operation with no returned value. New recoverable
APIs must declare their leading `Result<T>` return type explicitly. A direct
`std::expected<T, Error>` is equivalent, but the project alias is preferred.

Every expected-returning function must carry `[[nodiscard]]` on its declaration;
internal function definitions must carry it when they are their own declaration.
Do not discard a result using a cast, `std::ignore`, an unused variable or an
unchecked `.value()` as a substitute for handling it. A deliberate ignored result
needs a documented cleanup or failure-containment rationale and review. Compiler
diagnostics cannot detect every unchecked named variable or explicit discard.

Use `bool` for predicates and `std::optional<T>` for ordinary absence. The SPSC
queue's full/empty result is a documented admission outcome. These are not
alternative channels for I/O, SQL, allocation, validation or transaction errors.
For each new API, review whether absence/admission is an ordinary outcome or an
operation failure, and record that contract. Do not infer the answer from its
return type alone.

Exceptions are not the recoverable database error channel. At a documented
operation boundary, map supported allocation and callback failures to an error
after all launched work has quiesced. Do not declare an allocating operation
`noexcept` merely to terminate on exhaustion. Construction of an error string,
standard-library operations and allocations not yet covered by a boundary may
still throw. PMR's allocation interface follows its required `std::bad_alloc`
contract. Tool entry points may catch exceptional resource failures and return
a nonzero process status. Standalone native tools may use a documented local
`std::expected<T, Diagnostic>` or `std::expected<T, std::string>` error type and
map it to a diagnostic/nonzero process status. Existing grammar and assurance
tools also contain validation exceptions contained by their process entry-point
boundary; they are not engine error-channel examples. These facts preclude an
exception-free guarantee or a claim that those tools have all been converted to
expected internally.

`noexcept` is a contract, not an optimization annotation: use it only when all
paths, destructors and callbacks meet it. An infallible publication step may
require a previously checked prepared token and external publisher serialization.
Keep allocating preparation before a durable boundary. Preserve the specified
distinction between known rejection and indeterminate commit outcome.

## Ownership and representation

Define and review the [operational model](../spec/operational-model-v1.md) before
new component code or behavioural changes. Model control/data states, orthogonal
modes, guarded transitions, error successors, invariants and lifetime obligations.
An accepted design model requires implementation correspondence and evidence;
its existence is not an automatic proof of correctness.

Use RAII for files, locks, memory, threads, transactions and cleanup. Ownership
must be explicit: prefer values and `std::unique_ptr`; use `std::shared_ptr` only
for shared lifetime. Raw pointers, references, spans and string views borrow
their referents and require a documented lifetime where it is not local and
obvious. Never retain a view across owner destruction, reallocation, mutation or
publication without the relevant lifetime protocol.

Raw `new`/`delete` expressions and C allocation calls are forbidden in owned
production sources. Use standard factories/containers and `std::construct_at`
or `std::destroy_at` for explicitly managed object lifetime. Deleted special
members (`= delete;`) are allowed. A low-level allocator or native-resource
exception requires a reviewed policy change and focused tests; do not hide it
behind a macro or alias. Native OS file-handle acquisition remains subject to
RAII and checked OS error conversion.

Move ownership at a real handoff. Prefer a const reference or span for borrowed
input. Do not copy large rows, strings or catalogs merely to validate them.
Copying a private transaction state for isolation may be necessary and must not
be mislabeled zero-copy. A moved-from object is used only within its specified
valid state; independent SQL assignments must preserve their simultaneous
evaluation semantics.

Use explicit fixed-width integer codecs for persisted data and little-endian
encoding. Never persist a C++ object representation, pointer, enum layout,
padding or standard-library container. Check sizes, offsets, multiplication,
growth and narrowing before using them for indexing, allocation, I/O or file
layout. Favor subtraction-based bounds checks and the checked arithmetic helpers.
Do not rely on signed overflow or unchecked casts. C-style casts are rejected
by supported compiler warnings; use a named cast whose intent is reviewable.

## Concurrency and progress

State the owner, thread confinement, synchronization authority, publication
point and destruction boundary for each shared mutable structure. Every atomic
protocol requires an explanation of its memory orders and lifetime argument.
A native atomic's `is_lock_free()` describes that atomic only. It does not prove
that shared-pointer operations, allocation, reclamation, payload destructors,
callbacks, I/O or the complete database operation are lock-free.

Use bounded admission/retry behavior where the contract calls for it, and return
the specified busy/limit outcome. Never substitute an unbounded spin loop for a
missing lifetime or progress argument. Parallel execution must use a bounded
worker budget, disjoint output ownership and a defined completion/error boundary.
An operation may return only after its callbacks can no longer access borrowed
state. Parallelism must preserve SQL results, snapshot visibility and error
semantics; floating-point reductions need an explicit reproducibility contract.

## Automated enforcement

Use the [verification profiles](verification.md) to choose the appropriate bounded
campaign. Public headers compile as independent translation units. The default
source-policy build check is incremental: its executable, source contents and
generated path inventory invalidate the check, including file additions/removals.
CTest still executes the checker explicitly; an incremental stamp is not evidence
that source content was reviewed or that a verification tool is qualified.

Owned targets use strict compiler diagnostics, including conversion, shadowing,
old-style-cast and unused-result diagnostics where supported. Warnings are
errors. On the selected MSVC configuration, `/WX` and `/we4834` enforce its
supported diagnostics. These options are private to owned targets; downstream
applications choose their own diagnostics. A configure-time negative compilation
probe checks that ignoring `Database::open` fails, alongside the positive C++23
and public API probe. This demonstrates enforcement for the exercised compiler
and API, not for arbitrary downstream source.

The C++23 executable `glifistore_cpp23_policy` supplements those compiler checks:

```sh
build/glifistore_cpp23_policy --self-test
build/glifistore_cpp23_policy "$PWD"
build/glifistore_cpp23_policy --jobs 4 "$PWD"
ctest --test-dir build --output-on-failure --no-tests=error --timeout 60
scripts/dev.sh format
scripts/dev.sh format-check
```

The source checker inventories `.hpp`, `.cpp`, `.h`, `.cc`, `.cxx` and `.hxx`
under `include/`, `src/`, `tools/`, `cli/`, `examples/` and `benchmarks/`. It excludes generated
build trees, dependencies and tests. Each source is bounded to 8 MiB and the
inventory to 10,000 files. Paths and diagnostics are sorted; there is no network
access, download, timestamp or external analyzer dependency.

`--jobs N` selects one through four participants including the caller. Workers
inspect independent source files, and the caller reports results in the same
order as a serial check. The default and the CMake gate each use one participant.

Its comment/string-aware token scan enforces this precise subset:

- Reject spelled `new` and `delete` tokens, except `= delete;`.
- Reserve and reject spelled identifiers `malloc`, `calloc`, `realloc`, `free`,
  `aligned_alloc`, `exit`, `abort`, `quick_exit` and `_Exit`. This also catches
  qualified/parenthesized references and taking their addresses. Do not reuse
  these reserved names for an unrelated owned symbol.
- In public headers, require explicit `[[nodiscard]]` on recognized leading
  `Result<...>` and `std::expected<...>` function declarations/inline definitions.
  Reject trailing expected return syntax to keep that check unambiguous.
- Verify the exact `Result<T> = std::expected<T, Error>` alias in `error.hpp`.
- Check the explicit per-path function-name/overload-count inventory in the
  checker. A known API
  changed from expected to another return channel, removed, or given a different
  expected overload count fails until its contract change is reviewed.
- Within `include/` and `src/`, reserve known native OS/ISA headers, target macros
  and native API identifiers for `src/platform/`, as required by
  [PLAT-4](../spec/models/platform-boundary.md). Only `src/vfs/native_file.hpp`
  may include the private `platform/native_file.hpp` selector; all other private
  platform includes outside `src/platform/` fail. Include paths normalize slash
  spelling, `.` and `..` components and ASCII case for this comparison. Explicit
  native header names and SDK directory prefixes, target/ISA macro names and
  native API names/prefixes are maintained in the checker. Generic `open`, `read`,
  `write` and `sync` member names are not classified as native API calls.
  Nonliteral include operands in the portable core fail as uninspectable
  dependencies. Native tests, host tools, CLI, examples and benchmarks are outside
  this portable-core rule; the other applicable source rules remain in force.
- Reject unterminated comments/literals and unsupported source escapes or line
  splicing outside literals. Continued include directives and line comments are
  forbidden, including CRLF and trailing-horizontal-whitespace variants. Source
  line endings must be LF or CRLF; a lone CR is rejected. Ordinary and prefixed/raw
  string and character literals and comments are otherwise opaque to the scan.
  Include operands are retained as opaque tokens for the dependency rule, while
  allocation and expected-return checks ignore them; `<new>` is not an allocation
  expression. Same-line directive comments are supported; multiline comments
  within include directives reject as unsupported lexical input.

`--self-test` uses positive and deliberately violating in-memory fixtures. It
checks comments and literal exclusion, deleted members, raw allocation, forbidden
symbols, missing `[[nodiscard]]`, a bool replacement of a known expected API,
the alias contract, trailing returns, spelled macro bodies, malformed input and
diagnostic line numbers. Platform fixtures exercise retained operands, normalized
paths, the VFS selector, private backend leakage, native headers/macros/API names,
comments/literals and host-tool/CLI/example scope. It creates no files. Exit 0 means the scoped checks
passed; 1 reports source policy violations; 2 reports usage, unsupported lexical
input, I/O or tool failure and cannot be treated as a completed passing scan.

This executable is not a C++ parser, preprocessor, semantic analyzer or qualified
verification tool. It does not expand macros/token pasting, resolve arbitrary
type aliases, recognize every legal declaration form, infer newly added fallible
APIs, identify classes/namespaces/signatures from the name/count inventory,
prove result handling, match definitions semantically, or prove ownership,
overflow freedom, lifetime, exception safety or progress. Macro-generated APIs,
hidden banned operations and alternate error aliases are prohibited by this
policy and require review; a scan alone does not detect every such violation.
The bounded platform rule does not resolve transitive SDK dependencies, macro
aliases, unknown native APIs or semantic portability; a passing scan is not a
portability proof.
Add new fallible entry points to the contract inventory and review declarations,
definitions and callers together. Compiler diagnostics and focused tests supply
additional independent checks without closing these semantic gaps.

## Verification and evidence

Use the pinned formatter version, recorded compiler/standard-library versions,
fixed test seeds and bounded datasets. Keep commands, configuration, source
revision, diagnostics and material platform limitations with verification
evidence. Deterministic source tooling does not imply deterministic scheduling,
floating-point behavior, OS durability or reproducible binaries by itself.

Test requirements and boundary cases, not copies of implementation logic. Changed
persistence, commit, snapshot or recovery contracts require an ADR, updated
specifications, traceability and regression tests. Exercise relevant failure,
allocation and concurrency cases; use controlled barriers for specific schedules
and stress campaigns for additional schedules. Run ASan/UBSan and the separate
TSan configuration when applicable. A sanitizer runtime that cannot execute a
campaign is an open limitation, not a pass.

Line, branch or structural coverage must be measured with identified tools before
making numerical coverage claims. Passing tests and sanitizers do not prove all
interleavings, crash outcomes or SQL:2023 conformance. Independent verification,
tool qualification, DAL assignment and platform durability qualification remain
open as described in [assurance](../assurance.md). Remove temporary and obsolete
regenerable artifacts at handoff while retaining useful evidence and toolchains.
