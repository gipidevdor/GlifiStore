# Runtime documentation verification

GFS-EVID-DOCUMENTATION-GUIDE-20261206 records checks of the first-session
guide, runtime architecture, schema and recovery documentation on native
macOS arm64. The starting revision is
`31ca126896de6f7fc00a8e197f2a9aa239fd9cd4`. The checked change updates the
guide and its publication inputs. It uses the existing runtime and installed
quickstart sources.

| Check | Observed outcome |
| --- | --- |
| First-session CLI | Executing the published lines in a scratch directory produced the tab-separated pair `2`, `100` inside the transaction. A second process reopened the file and returned rows `1, 42` and `2, 58` in order. |
| Schema examples | The documented SQL and dot commands produced the same expected output in memory and on file. The duplicate composite key and NULL key component gave their expected constraint errors. The row counts remained 3 after those rejections and reached 4 after consolidation and the final insert. Reopening confirmed all 4. |
| Installed C++ example | The package smoke test installed and linked a standalone consumer and passed its CTest check. Doxygen includes that consumer's source in the first-session page. |
| Documentation policy and publication | The policy checked the included C++ example with the other publication inputs. The fixture passed its source scope and staged publication checks. Doxygen and Graphviz generated the site, four guides and four diagrams. |
| Local generated links | Checked 9,182 local links and anchors across 176 generated HTML pages and 29 distinct repository paths. Guide links resolved and their sections appeared in the generated navigation. The preceding revision has the same 23 unresolved generated index fragments, including one letter anchor on the enums index page. |

`SOURCE_SHA256SUMS` identifies the checked documentation and publication
inputs. The reproduction uses CMake 4.5.1, Doxygen 1.18.0, Graphviz 16.1.2
and clang-format 21.1.8 on Apple M4 with AppleClang 21.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
cmake -P scripts/check-documentation.cmake
cmake -DROOT="$PWD" -DBINARY_DIR="$SCRATCH" -P cmake/CheckDocumentationPolicy.cmake
cmake -G Ninja -S . -B "$SCRATCH/native" -DCMAKE_BUILD_TYPE=Release
cmake --build "$SCRATCH/native" --target glifistore
cmake -DBUILD_DIR="$SCRATCH/native" -P scripts/verify-install.cmake
cmake -P scripts/build-pages.cmake
```

Set `SCRATCH` to an existing scratch directory and run from the source root.
Use the built CLI for the [first-session transcript](../../../docs/doxygen/using-glifistore.md)
and [schema examples](../../../docs/doxygen/database-schema.md). Generate
the preceding revision and the candidate with the same Doxygen version when
comparing their generated links. The [example transcript](cli-examples.log),
[link check](generated-links.log) and [documentation generation log](doxygen.log)
record the observations. These checks cover the guide, examples and publication
path. Runtime conformance and durability claims remain governed by their
existing requirements and evidence.
