# Assurance approach

GlifiStore adopts an engineering process inspired by DO-178C and established
database verification practices. It remains a database architectural prototype.
No software level/DAL has been assigned; there is no aviation certification,
certification authority approval, qualified toolchain, independent verification
claim or demonstrated MC/DC coverage.

FAA [AC 20-115D](https://www.faa.gov/documentLibrary/media/Advisory_Circular/AC_20-115D.pdf)
recognizes DO-178C and related documents in the airborne-software approval context.
Applying selected practices to this repository does not place this database under
that approval or establish compliance. The actual standard, system context and a
competent certification plan would be needed for a compliance assessment.

Verification combines requirements-based tests, independent test approaches,
structural coverage, I/O and allocation fault injection, crash tests,
malformed-input tests and fuzz regressions. Selected external test cases do not
establish complete suite adoption or equivalent coverage.

[ADR 0002](adr/0002-sql-standard-determinism.md) selects SQL:2023 with applicable
published corrigenda. The [conformance contract](spec/sql-conformance.md) separates
official grammar provenance, complete Core/optional-feature tracking, semantic
correctness, reproducible generation/builds and replayable verification. A pinned
grammar hash or repeatable parser output does not establish SQL conformance.

## Traceability

`engineering/project.json` is the machine-readable project record. Each requirement
has a stable ID, a normative authority, implementation references, tests and evidence.
Hazards identify failure effects, prevention, containment and residual risk. Gates
remain open until their linked requirements and passing evidence justify a stronger
status. Design text and source presence alone cannot close a gate.

The C++23 assurance tool validates IDs, links, statuses and evidence references and
generates `docs/status.md`:

```sh
build/glifistore_assurance . --write-generated
build/glifistore_assurance .
```

A successful metadata check proves internal consistency of the record. It does not
prove that the test commands ran, that a requirement is complete or that a release
is accepted. The tool is not qualified under DO-330.

## Evidence retention and cleanup

The current checkout retains at most the two newest accepted benchmark campaigns,
listed in [the retention registry](../engineering/benchmark-retention.json).
Keep the final observations and their required provenance; remove older raw samples,
superseded runs and duplicate benchmark archives. Point older verification records
to immutable Git revisions containing their original measurements, so their
historical scope remains inspectable without retaining every run locally.
The [V3 private-paging checkpoint](https://github.com/gipidevdor/GlifiStore/tree/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence)
holds the archived benchmark measurements and performance qualification
artifacts from the December 2026 cleanup.

Correctness tests, useful failure evidence and benchmark/test source code have
separate value and are not deleted merely because a benchmark result expires.
Update affected result links and checksum manifests after pruning. Historical
verification statuses remain historical; cleanup does not establish fresh evidence.
Records for retired components can point directly to retained technical results.
Their original campaign descriptions remain in the
[evidence archive](https://github.com/gipidevdor/GlifiStore/tree/8a004c20f530151a4fdf59fbe01f997856e1c95d/engineering/evidence).
At each handoff, remove completed task caches, scratch databases, generated test
executables, build/profile output and bytecode caches. Preserve active work and
the toolchains/dependencies still required by the project.

## Lifecycle evidence

For each meaningful change:

1. Identify requirements, affected contracts and hazards before implementation.
2. Record a design decision when persistence authority, visibility, commit outcomes,
   ownership or compatibility changes.
3. Implement in C++23 with explicit ownership and checked binary codecs.
4. Run requirement-based normal, boundary and negative tests; add regressions for
   observed failures. Retain failed attempts when they explain an integration fix.
5. Record exact commands, compiler/platform, outcomes and limitations in evidence.
6. Review traceability and residual risks before accepting a milestone.

The target verification stack includes unit/property tests, SQL differential tests,
scalar/vector equivalence, fuzzing, concurrency schedules, crash-boundary fault
injection, disk-full/short-I/O/OOM tests and native platform matrices. Coverage tools
must distinguish statement, branch/decision and MC/DC metrics. A passing local
suite establishes only the recorded local result.

Deterministic campaigns must capture clock/entropy/I/O/scheduler inputs and concrete
traces, use reviewed expected outcomes and an independent reference model, and
retain explored bounds. State which artifacts are byte-reproducible and under
which exact toolchain/SDK. Unordered SQL results, approximate reductions and
concurrent winners require their own contracts. These policies are targets until
the corresponding implementation and evidence exist.

Independence of verification, objective tailoring by software level, configuration
management, problem reporting, tool qualification, external audits and sustained
regression campaigns remain open work. No performance or durability claim may
exceed its retained platform-specific evidence.
