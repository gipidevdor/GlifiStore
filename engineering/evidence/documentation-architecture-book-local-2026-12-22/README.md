# Architecture book and Doxygen publication verification

Evidence `GFS-EVID-DOCUMENTATION-BOOK-20261222` supports GFS-REPO-001 and
GFS-VERIFY-001. The documentation comprises a book landing page, six
chapters, fourteen new vector figure sources and the existing companion
guides and C++ API reference. The publication refinement is specified in
[the documentation policy model](../../../docs/spec/models/documentation-policy.md).

## Native functional examples

The immutable local archive commit
`d31846e04f5f00fac4b13ddeea11de848f3f4338` identifies the accepted source of the
22 December 2026 narrow-text-durability campaign. Its 199-file candidate
manifest has SHA-256
`51e3268ae79d383585a694e017157423fc980a0d1f8ce437b350f2b143b03795`.
The example verification used `git archive` to extract that exact revision
into a private temporary directory, then verified every manifest entry with
`shasum -a 256 -c` before and after the Release build. The host was macOS
27.3.1 (26C91), arm64, Apple Clang 21.0.0 (clang-2100.5.3.3), with the pinned
clang-format 21.1.8. The archive passed both formatting modes across 221
owned native sources. The build used the repository's existing formatter
through `CLANG_FORMAT`.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
cmake --preset release -G Ninja
cmake --build build --target glifistore glifistore_assurance --parallel 3
```

The four sessions from [Chapter 2](../../../docs/doxygen/book-client.md)
were executed against one freshly created V3 file in a private scratch
directory. A transcript oracle compared stdout byte for byte, checked the
process exit status and the expected diagnostic, and required empty stderr
for successful sessions.

| Step | Exit status | Expected and observed result |
| --- | ---: | --- |
| Initial rows, explicit UPDATE, rollback, consolidation | 0 | Three aggregate rows `(3,2,100)`, `(3,3,118)`, `(3,2,100)`, followed by ordered rows `(1,42)`, `(2,NULL)`, `(3,58)` |
| Reopen and SELECT | 0 | `(3,2,100)` |
| Successful private INSERT followed by a duplicate-key INSERT, SELECT and commit | 1 | Rows `(1,42)`, `(2,NULL)`, `(3,58)`, `(4,10)` and diagnostic `duplicate PRIMARY KEY at 0` |
| Reopen after that session | 0 | `(4,110)` |

In both independent memory and V3 file databases the exact SQL examples
from [Chapter 3](../../../docs/doxygen/book-sql.md) yielded the following
outputs.

| Example | Expected and observed result |
| --- | --- |
| DECIMAL addition of 12.30 and 0.45 | `12.75` |
| Two matches and one missing match in a LEFT JOIN | `(1,10)`, `(1,12)`, `(2,NULL)` |
| Parameterized ordered interval, bound BIGINTs 10 and 15 | `(12,8)`, `(13,16)`, `(14,9)` |
| Compiled Chapter 2 C++ `count_meter_rows`, 600 narrow rows | `600` |
| Separate `QueryPages::next` sequence on those rows | Batch lengths 256, 256, 88, then empty optional |

The C++ consumer compiled the chapter's function verbatim with Apple Clang
in C++23 mode and linked the archived build's Engine, Storage, Grammar and
Foundation libraries. It created the example schema, populated 600 rows,
checked the function, independently checked the four pull outcomes and
executed the exact ordered query with two typed bound values. Every
assertion passed. This is a functional witness on the verified archived
source. Concurrent modifications to native source in the live checkout,
including new V3 refinements, have their own qualification obligations.
The live checkout's final read-only formatter check passed on 223 owned
native sources using clang-format 21.1.8. The archive was used for the
formatter's write mode and the native example build to preserve the
concurrent source work in the live checkout.

The same archived source passed the complete enabled `scripts/dev.sh analyze`
profile with Homebrew LLVM 23.1.7. The first configuration attempt selected
the macOS SDK's external SQL reference library, which lacked the linkable
resource-limit API required by that profile. Configuration succeeded after
selecting the installed full reference development headers and library. The
final build and tool-version steps passed, and the 199-file source manifest
remained exact at completion. The [Release build log](archive-release-build.log.gz),
[analysis configuration](archive-analyze-configure.log),
[analysis build log](archive-analyze-build.log.gz),
[analyzer version](archive-analyze-tool-version.log) and
[final manifest check](archive-source-check.log) preserve the local evidence.

## Publication verification

The live documentation check and the controlled staged-publication fixture
exercise the changed documentation tooling. The fixture verifies the source
revision substitution of book links, preservation of immutable historical
links and nested module paths, required book-page and figure validation,
preservation of the previous site when a chapter or figure is missing, and
stage cleanup. Doxygen generated the actual HTML
book and Graphviz rendered the authored diagrams without warnings.
The final local build used Doxygen 1.18.0 and Graphviz 16.1.2. The naming
policy checked 535 source files, and the staged-publication fixture passed.
Inspection of the generated HTML resolved 117 internal link destinations,
124 distinct repository source paths, 43 stable section anchors, all fourteen
book SVG objects and all six chapter links in both the contents and the
navigation tree. The [source checksums](source-sha256.txt) identify the book
and figure sources, stylesheet, Doxygen template and publication tooling
that passed those checks.

```sh
cmake -P scripts/check-documentation.cmake
cmake -DROOT="$PWD" -DBINARY_DIR="$PWD/build" -P cmake/CheckDocumentationPolicy.cmake
cmake -P scripts/build-pages.cmake
```

The two accepted performance campaigns remain linked to their original source
identity, raw measurements and statistics. An independent replay reproduced
twelve summary rows from the retained compressed raw observations, covering
eight-client mixed-operation read P99, million-row main-file extent and clean
reopen in the delta and consolidated layouts of both campaigns. The replay
agreed with the reported per-arm medians and the paired median, minimum and
maximum ratios. This check is an evidence-reading exercise, with no new
performance campaign or qualification claim.
The book's mathematical arguments establish properties of the stated models
under their explicit premises. The publication tests and example executions
provide finite supporting observations of the respective implementation
boundaries.

## Cleanup

The private archive, its native build and disposable example sources,
executables, databases and figure previews were removed after retaining this
verification record and the selected logs. The removed workspace occupied
1,161,672 KiB (1.108 GiB). The rendered local site remains available under
`build/pages`, and the benchmark retention registry still contains both
accepted campaigns. The documentation publisher and its fixture left no
staging directories.
