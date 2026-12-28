# GlifiStore architecture book {#architecture_book}

GlifiStore combines transactional writes and analytical reads in one
embedded C++23 library. These six chapters follow a statement from the
application to disk and back. The implementation is an architectural
prototype for native macOS.

## Contents {#book_contents}

| Chapter | What you will learn |
| --- | --- |
| @subpage book_foundations "1. Foundations" | How rows, snapshots and ownership define the database. |
| @subpage book_client "2. Programming" | How to bind parameters, commit changes, read results and recover from errors. |
| @subpage book_sql "3. SQL execution" | How the engine parses, binds and evaluates a query. |
| @subpage book_storage "4. Storage and recovery" | How pages, keys and the write-ahead log preserve a generation. |
| @subpage book_verification "5. Concurrency and verification" | How readers and writers interact and what the native measurements establish. |
| @subpage book_tooling "6. Implementation" | Where to find the code, build tools, tests and assurance records. |

@image html book-system.svg "Figure 1. Public calls select a snapshot, execution prepares values or private changes, and a single authority publishes successor generations."

[Open Figure 1 at full size](book-system.svg)

## Reading the book {#book_reading}

To embed the library, start with @ref book_client "Chapter 2" and the
@ref usage_guide "first session". To study the database design, follow
@ref book_foundations "Chapter 1", @ref book_sql "Chapter 3" and
@ref book_storage "Chapter 4" in order. For a change to the engine, use
@ref book_tooling "Chapter 6" to connect the implementation to its
specifications, decisions and tests.

The mathematical derivations establish properties of the abstract models
under explicit assumptions about input admission, arithmetic, lifetimes and
identity. Correspondence with the C++ implementation requires an additional
refinement argument at each boundary. Test oracles, fault injection, race
profiles and native measurements contribute finite evidence of that
correspondence. Each empirical result applies to its recorded source identity
and workload.

## Mathematical arguments and empirical witnesses {#book_arguments}

The following paths connect the theoretical arguments to observable behavior.

| Question | Derivation and evidence |
| --- | --- |
| How can a system preserve an invariant across a sequence of operations? | @ref book_foundations_transitions "Induction over guarded transitions" and @ref book_client_experiment "the private-view and rollback experiment". |
| Which SQL transformations preserve values, multiplicities and diagnostics? | @ref book_sql_scalars "Three-valued logic and scalar algebra", @ref book_sql_relations "relational multiplicities and checked reductions", and @ref book_sql_evidence "native executable witnesses". |
| How do physical bytes encode logical identity and survive interruption? | @ref book_storage_coordinates "Checked page coordinates", @ref book_storage_rows "record geometry", @ref book_storage_wal "redo and crash-cut analysis" and @ref book_storage_evidence "storage measurements". |
| Under what conditions can readers and writers proceed concurrently? | @ref book_verification_histories "Snapshot histories", @ref book_verification_file_gate "the nonintersection argument" and @ref book_verification_parallel "disjoint work and acknowledgment". |
| How can performance claims be tested and reproduced? | @ref book_verification_empirical_method "Paired measurement methodology" and @ref book_tooling_traceability "the traceability chain from specification to evidence". |

The normative [client contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md),
[operational models](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/operational-model-v1.md),
[V3 wire specification](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/storage-v3.md) and
[verification status](https://github.com/gipidevdor/GlifiStore/blob/main/docs/status.md)
define the detailed scope to which the book refers throughout. SQL:2023 Core
conformance, general cost-based planning,
automatic placement, background consolidation, full system memory governance
and physical durability qualification remain open product or assurance work.

## Companion reference guides {#book_reference_guides}

| Task | Reference |
| --- | --- |
| Build and execute the first SQL or C++ session | @ref usage_guide |
| Find an API method, type or parameter | @ref cpp_api |
| Review entry points, pins and physical reads | @ref runtime_architecture |
| Design a schema and choose storage intent | @ref database_schema |
| Inspect the file format and error boundaries | @ref storage_format |
| Review workloads, optimizations and remaining gaps | @ref performance and @ref performance_results |

Start with @ref book_foundations.
