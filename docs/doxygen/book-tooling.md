# Chapter 6. Reading, building and verifying the implementation {#book_tooling}

@ref book_verification "← Chapter 5" · @ref book_contents "Book contents"

@tableofcontents

## 6.1 Source tree and architectural dependencies {#book_tooling_source}

The public library, native build tools and tests are written in C++23. CMake
establishes target admission, checks the required compiler and standard library
features, and integrates the pinned formatter with the owned source
inventories. Native macOS is the admitted build operating system. Additional
Apple operating systems require their own admission and qualification, and the
retained execution evidence concerns Apple arm64.

@image html book-build.svg "Figure 6.1. Build-time grammar artifacts, library dependencies, public consumers and verification tools."

[Open Figure 6.1 at full size](book-build.svg)

| Target or area | Location and responsibility |
| --- | --- |
| `GlifiStore::Foundation` | `src/memory/`, `src/types/`, `src/concurrency/` and public foundations. Scalar values, memory and bounded execution. |
| `GlifiStore::Grammar` | `src/lexer/`, `src/parser/`. Runtime lexer, handwritten statement and Pratt parser, generated grammar tables. |
| `GlifiStore::Storage` | `src/storage/`, native platform file and checksum adapters. Checked page and WAL wire representations, typed page roles and durable file authority. |
| `GlifiStore::Engine` | `src/core/`, `src/catalog/`, `src/execution/`. Snapshot and transaction policies, logical execution, sparse and staged writes. Depends on Grammar and Storage. |
| `glifistore` | `cli/main.cpp`. Public library client and line-oriented session. |
| C++ headers | `include/glifistore/`. Public database, SQL AST/parser, values, codecs, memory and concurrency contracts. |
| Private platform | `src/platform/`. Darwin file and scheduling adapters, CPU kernels and opt-in Metal experiments. |
| Grammar compiler and auditor | `tools/grammar_compiler/`, `tools/sql_grammar_audit/`. Generated tables and pinned SQL standard source analysis. |
| Native policy and assurance tools | `tools/cpp23_policy/`, `tools/assurance/`. Lexical and metadata checks. |
| SQL logic runner | `tools/sqllogictest/`, `tests/sql_logic/`. Result and error oracles, selected common and engine-specific SQL cases. |
| Tests, fuzzers, benchmarks | `tests/`, `fuzzing/`, `benchmarks/`. Component, integration, malformed input, failure, race and performance observations. |
| Project records | `docs/spec/`, `docs/adr/`, `engineering/project.json`, `engineering/evidence/`. Contracts, decisions, traceability and retained observations. |

In the build graph, Grammar and Storage depend on Foundation, while Engine
depends on Grammar and Storage. This dependency structure enables the lower
layers to use checked scalar types and byte interfaces independently of SQL
transaction policy. The public database API enters Engine, whose publication
authority invokes Storage's checked file protocol in V3 file mode. The private
platform boundary isolates native system interfaces. Metal experiments are
separately enabled and have independent equivalence and measurement obligations.

The compiler and auditor are host executables used during the build. The
grammar compiler consumes `grammar/sql.ebnf` and generates
`generated/glifistore/sql/generated_grammar.hpp`. The auditor checks the
pinned official SQL Foundation BNF XML and its manifest, emitting a generated
source audit JSON and grammar IR JSONL. The latter preserves artifact
provenance and source constructs. The runtime handwritten parser remains
subject to syntax and semantic equivalence checks. Native build admission
requires these tools to execute on the host. Cross-target builds would also
require a reviewed mechanism for constructing and invoking host tools.

## 6.2 Follow a requirement from specification to a test {#book_tooling_traceability}

A change begins with an identification of the affected operation and its
transitions. A V3 COMMIT, for example, spans SQL visibility, private
preparation, allocation, page checks, image order, WAL synchronization,
recovery, native I/O and publication ownership. Changes to persistence,
commit, snapshot or recovery contracts require an architecture decision
record. The component model specifies modes, state, guards, invariants,
resource limits and failure outcomes.

The project record `engineering/project.json` assigns identities to
requirements and hazards and connects their authority, implementation, tests,
evidence and open gates. The `glifistore_assurance` tool checks the consistency
of these relationships and can generate `docs/status.md`, which records the
scope of previous observations. Successful metadata validation establishes the
validity of the listed relationships within the tool's checked domain.
Verification of component behavior requires corresponding oracles and native
execution evidence.

Here are examples of how to navigate the evidence chain.

| Question | Authority and source | Example test or observation |
| --- | --- | --- |
| Can a failed statement leave the earlier private writes intact? | [Client semantics](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md), `src/core/database.cpp`, `src/core/paged_transaction.cpp` | `tests/engine_tests.cpp`, `tests/v3_public_database_tests.cpp` |
| Can a strategy omit a scan while retaining its work charge and diagnostic order? | [Execution algebra](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/execution-algebra.md), `src/execution/executor.cpp` | `tests/property_tests.cpp`, relational integration and SQL logic cases |
| Can the durable file expose a successor after a WAL interruption? | [V3 file model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-file-foundation.md), `src/storage/paged/file.cpp`, `src/storage/paged/replay.cpp` | `tests/paged_storage_tests.cpp`, `tests/concurrent_writer_fault_tests.cpp`, native recovery evidence |
| Does a worker release all input borrows before returning? | [Engine concurrency](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/engine-concurrency.md), `src/concurrency/parallel_executor.cpp` | `tests/parallel_tests.cpp`, concurrency-labeled native tests and race profiles |
| Is a measured optimization equivalent within its admitted shape? | [Native performance invariants](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/native-performance-invariants.md), physical strategy source | @ref book_verification and the retained @ref performance_results |

## 6.3 Reproduce the build and select verification profiles {#book_tooling_build}

Run these commands from the repository root with the documented native compiler,
SDK, CMake 3.25 or later and the formatter version in `.clang-format-version`.
Build presets share the same build tree and select a configuration. Allow each
profile to finish before configuring another in that tree. The toolchain must
provide C++23 `std::expected` and the target-required features.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Use the development script for coordinated profiles.

| Command | Scope |
| --- | --- |
| `scripts/dev.sh format` and `scripts/dev.sh format-check` | Apply the pinned formatter and check the owned native source inventory. |
| `scripts/dev.sh check` | Quick native build and test gate with policy and workflow checks. |
| `scripts/dev.sh verify` | Full native correctness suite under the admitted address and undefined-behavior sanitizer profile. |
| `scripts/dev.sh races` | ThreadSanitizer configuration and labeled concurrency tests. |
| `scripts/dev.sh analyze` | Enabled native targets under the configured clang static analysis policy. |
| `scripts/dev.sh coverage` | Native structural coverage profile with its recorded metrics. |
| `scripts/dev.sh fuzz` | Bounded fuzz profile using the supported toolchain. |
| `build/glifistore_assurance .` | Validate requirement, evidence and status metadata. |
| `cmake -P scripts/check-documentation.cmake` | Check the documentation naming policy across all declared current publication inputs. |

Tool availability and required build flags are detailed in the
[building guide](https://github.com/gipidevdor/GlifiStore/blob/main/docs/development/building.md),
[verification profiles](https://github.com/gipidevdor/GlifiStore/blob/main/docs/development/verification.md)
and [C++23 policy](https://github.com/gipidevdor/GlifiStore/blob/main/docs/development/cpp23-policy.md).
The source formatter gate is mandatory even on explicit target builds and
`BUILD_TESTING=OFF`. A compiler/SDK combination must pass its target and feature
checks before executing native tests. SQL standard conformance, broad native
platform qualification and structural coverage obligations remain distinct
engineering activities.

## 6.4 Security and failure review at each boundary {#book_tooling_security}

Every entry point receives inputs with different authorities. SQL and bound
values determine what operation is requested. The catalog and persisted bytes
are checked for identity, shape, extent, checksum, ordering and other role
invariants before deriving work or addresses. Compiler input, grammar input,
and publication sources have their own checked tooling boundaries.

| Boundary | Protected state | Review question |
| --- | --- | --- |
| SQL and typed binding | Visible schema, row constraints and work budget | Are shape, types, lengths, NULL behavior and first diagnostics preserved before private mutation? |
| Catalog and V3/WAL bytes | Exact owner, generation, references and file extent | Are integers, page IDs and derived offsets checked before I/O, allocation and dereference? |
| Native callbacks and parallel work | Immutable borrows and disjoint outputs | Does every accepted callback acknowledge completion before releasing borrowed input? |
| Commit and recovery | Published catalog and durable outcome | Are rejection, rollback, poison and indeterminate effects distinct and tested? |
| Native file and scratch | Locked owner, bounded admission and safe path | Is cleanup restricted to resources acquired by the operation? |
| Documentation and grammar tools | Source provenance and prior publication | Is the canonical input admitted and is installation guarded by generation success? |

GlifiStore's [security policy](https://github.com/gipidevdor/GlifiStore/blob/main/SECURITY.md)
describes the prototype threat model and reporting boundaries. The code review
should name the protected asset, authority, guard, failed successor and
residual risk. Fault injection explores returned failures and bounded crash
cuts. Checksums detect damaged bytes. They carry no cryptographic
authentication contract. The process currently trusts its admitted native
environment and explicit caller lifetime preconditions.

## 6.5 Documentation and the architecture book {#book_tooling_documentation}

The single-page overview links to a dedicated Doxygen index, the guides,
book chapters, public header reference and latest accepted performance report.
The plain-text `llms.txt` index links to selected source documents at the
same revision. Doxygen reads the checked source
and Graphviz generates vector diagrams. Public guides can reference public
types by name. Chapter figures are reproducible DOT sources under
`docs/doxygen/diagrams/`. They describe the book's actual models and include
captions that identify the relation depicted.

The Pages build performs the documentation policy gate first. It generates an
isolated candidate containing the book, companion guides, API pages, diagrams
and branded site. The selected performance report is the first accepted entry
in `engineering/benchmark-retention.json`. The generator relocates repository
links to the selected source revision, preserving immutable historical links.
After all required pages and figures exist, the candidate can be installed under the
publisher's lock. Reported generation failure preserves the previous site.

After installing Doxygen and Graphviz with the local development toolchain,
run the following command.

```sh
cmake -P scripts/build-pages.cmake
```

The local preview opens at `build/pages/index.html`, with the book available
at `build/pages/api/architecture_book.html`. The repository's publication
workflow builds the site from the exact selected source commit.

The [documentation policy model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/documentation-policy.md)
and [publication guide](https://github.com/gipidevdor/GlifiStore/blob/main/docs/development/github-publication.md)
define the input inventory, generated-page guard, publication failure and
installation behavior. Test `documentation_policy` exercises the policy and
staged publication path using controlled generator outcomes. The book's
[local verification record](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/documentation-architecture-book-local-2026-12-22/README.md)
documents the generated pages, figure and link checks, and executable
examples.

## 6.6 Glossary and further study {#book_tooling_glossary}

| Term | Meaning in this book |
| --- | --- |
| HTAP | Hybrid transactional and analytical processing over shared logical data. GlifiStore implements a bounded prototype on the path to the full product target. |
| Catalog | The database's logical map of named table definitions, revisions and data owners. |
| Generation | One published version of the database view, or the epoch identifying its checked V3 roots. |
| RootSet | Typed V3 page identifying the durable catalog and other published roots, bound to the committed generation. |
| RowId | Stable logical row identity, distinct from an ordinal or physical page address. |
| Locator | Directory-owned witness resolving a row identity and version to a record, segment position or tombstone. |
| Delta / base | Recent live changes and the consolidated prefix or immutable column representation under a single schema. |
| WAL | Redo write-ahead log that carries checked complete after-images and metadata for recovery. |
| Pin | Retained owner that keeps a database generation or page reference alive under its lifetime contract. |
| Reserve credit | Durable evidence of a certified unreachable page address eligible for reuse by a later admitted commit. |
| Logical work | Checked operation charges used by the SQL resource contract, including work accounted for by a validated shortcut. |
| Refinement | The relationship between concrete execution and the abstract result, diagnostic, lifetime and successor-state contract. |
| Oracle | Independently specified expectation of a value, sequence, error or state transition checked by a test or experiment. |
| Native evidence | Recorded observations on identified hardware, OS, toolchain, source and workload with explicit scope. |

Revisit @ref architecture_book to navigate the chapters. For ongoing development
consult the [roadmap](https://github.com/gipidevdor/GlifiStore/blob/main/docs/roadmap.md),
[architecture decisions](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/README.md),
[assurance approach](https://github.com/gipidevdor/GlifiStore/blob/main/docs/assurance.md),
and [status and residual risks](https://github.com/gipidevdor/GlifiStore/blob/main/docs/status.md).
