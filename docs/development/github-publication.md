# GitHub Pages and repository presentation

[GlifiStore](https://gipidevdor.github.io/GlifiStore/) introduces the prototype,
runs through a first query and explains the two storage layouts on one page.
The [documentation](https://gipidevdor.github.io/GlifiStore/api/) opens a separate
Doxygen reference with guides, the architecture book and the C++ API.

| Entry point | Source | Purpose |
| --- | --- | --- |
| [Product page](https://gipidevdor.github.io/GlifiStore/) | [HTML](../../site/index.html) and [CSS](../../site/site.css) | Try SQL in memory and find the API. |
| [Documentation](https://gipidevdor.github.io/GlifiStore/api/) | [Guide index](../doxygen/index.md) and [Doxyfile](../Doxyfile.in) | Choose a task or look up a type. |
| [First session](https://gipidevdor.github.io/GlifiStore/api/usage_guide.html) | [Walkthrough](../doxygen/using-glifistore.md) and [C++ example](../../examples/quickstart/main.cpp) | Commit, reopen and run the installed client. |
| [Architecture book](https://gipidevdor.github.io/GlifiStore/api/architecture_book.html) | [Six chapters](../doxygen/book.md) and [diagrams](../doxygen/diagrams/) | Follow execution, storage and verification decisions. |
| [llms.txt](https://gipidevdor.github.io/GlifiStore/llms.txt) | [Plain-text index](../../site/llms.txt) | Find raw sources for the current behavior, limits and examples. |

## Build and publish

Run these checks at the repository root with CMake 3.25 or later, Doxygen
and Graphviz. No database build is needed for the site.

```sh
cmake -P scripts/check-documentation.cmake
cmake -DROOT="$PWD" -DBINARY_DIR="${TMPDIR:-/tmp}" -P cmake/CheckDocumentationPolicy.cmake
cmake -P scripts/build-pages.cmake
```

Open `build/pages/index.html`. Follow **Run a query**, check the
[build requirements](building.md#requirements) and run the commands on a
Mac. The sum should be `100`. The copy control appears when the browser
provides clipboard access. Commands and navigation remain available without
JavaScript. Check the narrow layout, keyboard focus and the links to the
first session, the C++ API, the book and the performance report.

The [browser test](../../tests/doxygen-navigation.mjs) runs on the generated
site before Pages uploads it. To repeat it, start a matching ChromeDriver
on port 9515 and run `node tests/doxygen-navigation.mjs` with Node.js 22 or
later. Stop the driver when finished. The test opens two levels in chapter 4,
checks text bounds and follows a section link. It also checks the performance
guide and the Database class. Resize the same window through both breakpoints
and back to desktop to catch saved widths that collapse a navigation pane.

### How links stay in sync

The [publisher](../../scripts/build-pages.cmake) checks all declared textual
inputs before invoking the [generator](../../scripts/generate-pages.cmake).
Local previews point to `main` and identify themselves in Doxygen. The
[Pages workflow](../../.github/workflows/pages.yml) supplies a full Git commit
ID. The product page links to that revision. The publisher stages each guide
once and pins its repository links to the same revision. Historical links
retain their original commit IDs. The [repository README](../../README.md)
and Doxygen entry page can evolve independently.

Keep the heading and one source per list item in [llms.txt](../../site/llms.txt).
Use absolute raw GitHub URLs for this repository on `main`. Generation
checks the target paths in the checkout and pins the URLs in the published
copy. It does not contact GitHub. Verify the raw links after deployment.

Doxygen reads the staged guides and public headers. Graphviz renders each
illustration as SVG. The [navigation check](../../scripts/doxygen-navigation.cmake)
corrects links to grouped enum values in the crawler and expandable file
tree. It also restores a missing jump target on single-initial indexes.

The [performance overview](https://gipidevdor.github.io/GlifiStore/api/performance.html)
keeps its dated baseline. The [latest report](https://gipidevdor.github.io/GlifiStore/api/performance_results.html)
follows the first campaign in the [retention registry](../../engineering/benchmark-retention.json).
Check that evidence links resolve to the selected revision. Raw observations
stay in the repository.

### Installation and deployment

The publisher builds a private candidate and checks required assets, API
pages, book chapters, illustrations and both performance pages. A failed
generation leaves the previous site in place. Successful installation
replaces `build/pages/` under a lock and drops obsolete pages. If promotion
and restoration both fail, the diagnostic identifies the surviving copy.

Select **GitHub Actions** in **Settings → Pages**. Pull requests, pushes to
`main` and manual dispatches test the publication steps and build the site.
Only `main` can deploy through
the `github-pages` environment. The deployment job alone requests Pages
write and OIDC permissions. Action revisions are pinned and the build logs
the Doxygen and Graphviz versions. Generated output stays out of Git.

## Language statistics

[.gitattributes](../../.gitattributes) excludes CMake and shell support files
from language totals and classifies documentation, evidence, design and
grammar sources by purpose. GitHub updates [language statistics](https://github.com/github-linguist/linguist/blob/main/docs/how-linguist-works.md)
asynchronously after a push.

## Traceability and limits

The [publication model](../spec/models/documentation-policy.md) and
[fixture](../../cmake/CheckDocumentationPolicy.cmake) support **GFS-REPO-001**
and **GFS-HAZ-004** in the [project record](../../engineering/project.json).
The [initial publication record](../../engineering/evidence/github-publication-2026-11-29/README.md)
and [architecture book record](../../engineering/evidence/documentation-architecture-book-local-2026-12-22/README.md)
describe the revisions they tested. The [verification status](../status.md)
and [assurance approach](../assurance.md) define the remaining limits.
Publishing documentation confers no platform or durability qualification.
