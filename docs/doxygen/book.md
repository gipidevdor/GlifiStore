# GlifiStore architecture book {#architecture_book}

**An illustrated study of an embedded relational database in C++23**

GlifiStore is an embedded database designed for hybrid transactional and
analytical processing (HTAP). Because applications link the engine as a
library, transactional writes and analytical reads share a single catalog,
commit authority and durable V3 format within the application process. The
current implementation is an architectural prototype for native macOS. It
supports a bounded SQL language, immutable snapshots, explicit consolidation,
checked page-based storage and specialized execution strategies.

@image html book-system.svg "Figure 1. The system at a glance. Public calls select a snapshot, execution prepares values or private changes, and a single authority publishes successor generations."

## Contents {#book_contents}

| Chapter | Subject and learning objectives |
| --- | --- |
| @subpage book_foundations | Build the abstract database model from relations, identity, generations, ownership and invariants. Derive storage, work and refinement obligations. |
| @subpage book_client | Follow a SQL session, embed the C++23 library, use typed parameters, choose result ownership and reason about failures. |
| @subpage book_sql | Trace SQL text through lexing, parsing, binding, relational semantics, checked operators and the physical strategies that implement them. |
| @subpage book_storage | Derive the durable page graph, records, column segments, keys, commit and recovery protocol, including their mathematical and empirical constraints. |
| @subpage book_verification | Understand concurrency, native specialization, evidence, experiments and the limits of their conclusions. |
| @subpage book_tooling | Navigate the implementation, build graph, grammar tools, tests, assurance records and documentation pipeline. |

Each chapter relates an abstract model to the data structures, ownership
rules and algorithms that implement it. Worked examples derive the expected
results before examining their computation. Figures illustrate the flow of
data and control, the lifetime of resources, physical representations and
concurrent schedules. Experimental results retain the original measurement
boundaries, units, hardware configuration and source identities, with links
to the underlying observations.

## Reading the book {#book_reading}

- Application developers can begin with Chapter 2 and the
  @ref usage_guide, then use the @ref cpp_api reference to choose entry points.
- Database students can follow Chapters 1, 3 and 4 in order. Chapters 2 and 5
  connect the derivations to the observable API and experimental method.
- Contributors should use the entire book with the linked normative
  specifications, architecture decisions, implementation and tests. Chapter 6
  explains how to locate each of those artifacts.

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
