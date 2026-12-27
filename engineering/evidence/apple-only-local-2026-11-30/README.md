# Apple-only admission and native scheduling — 2026-11-30

Scope: GFS-PLATFORM-001, GFS-REPO-001, GFS-PARALLEL-001 and ADR 0029.
The prior Apple-only and scheduling models were reviewed before their code.
This campaign changes supported build admission and private source selection;
wire bytes, transaction outcomes and required file/directory synchronization
remain unchanged. macOS is the admitted Apple operating system. Other Apple
SDKs, simulators and cross-build delivery remain outside current admission.

## Verification

- 48/48 native Debug ASan/UBSan CTest checks passed, including adapter, storage,
  page-WAL faults, concurrent writers, SQL, metadata and formatter gates.
- 8/8 separate ThreadSanitizer checks passed, including the new Dispatch adapter.
- Native configuration rejected eight unsupported/cross requests; the target
  header accepted the actual macOS compiler and rejected ten synthetic unsupported
  or ambiguous target combinations. SDK-name and invalid-SDK probes passed.
- Installed-package use passed its standalone C++ consumer; six unsupported OS
  consumers and a cross-build request rejected at the intended package guard.
- Pinned clang-format 21.1.8 write/check passed. Corpus integrity and documentation
  naming policy remain separate checks.

The first local CTest invocation lacked the formatter environment and therefore
ran no dependent tests; its output is retained as tests-format-environment-first.log.
The corrected invocation exported the pinned formatter to both build and tests.
Strict compilation also exposed an SDK macro extension and the source policy
caught a formatter-created line splice in the new experiment; both were corrected
without weakening diagnostics before accepted verification.

## Scheduling experiment

The optional development tool compares identical integer work using sequential
execution, the retained bounded pool and a private synchronous Dispatch adapter.
It checks every sample against an independent closed-form result. The Dispatch
adapter is a measurement candidate; production executor selection is unchanged.

The exploratory Release run used four workers, five shapes and seven samples per
backend, giving 105 verified timing observations. All records identify an optimized,
uninstrumented build. Short work favored sequential execution; the retained pool
was faster than Dispatch in the measured medium and large shapes. These descriptive
observations do not establish p99, energy, full-query throughput or a universal
scheduler winner. They support measuring work granularity before changing defaults.

Raw exploratory observations are archived in the implementation revision, rather
than becoming another accepted benchmark campaign in the active checkout. The
current two-campaign registry remains authoritative for accepted raw performance
results. [Immutable exploratory observations](https://github.com/gipidevdor/GlifiStore/blob/1a423a0f35f94c75dbdcbbe9fcac914173e08547/engineering/evidence/apple-only-local-2026-11-30/scheduling-exploratory.csv).

## Limits

Native local Apple-silicon evidence only. No new release or assurance gate is closed.
No physical-power-loss, exhaustive allocation/error/interleaving or platform-wide
performance qualification follows. Historical evidence retains its original source
identity. Source manifests identify the exact tested bytes after integration.

## Integration and presentation

Integrated onto ac31675, preserving the concurrent native SQL/storage work. The
source manifest seals the delivered code and presentation bytes. The conceptual
hero uses the original One Gesture artwork; the layered icon project was decoded
and exported by Apple ictool 27.2 (143) into seven 1024px appearances and three
32px previews. SVG source, native document, ZIP, checksums and exact verification
records are under design/icon-composer. Interactive editing was unavailable while
the Mac was locked; native decoder/export and visual preview checks completed.

The static product page was inspected in the browser at its ordinary viewport
and a 390px mobile layout, with loaded hero/mark assets and no horizontal document
overflow. Keyboard focus, reduced motion, image alternatives and local/API/download
links were checked. The public API remains generated from current C++ headers.
