# GitHub language statistics and documentation publication

GitHub Pages publishes the product site at
<https://gipidevdor.github.io/GlifiStore/> and the current README, first-session
guide, design guides and public C++ reference under `/api/`. The guide diagrams
cover the runtime, catalog, commit and file layout. The first-session page
includes the same C++ source used by the installed-package smoke test.
The source revision on the generated homepage identifies the checkout used
to build the site. The storage and runtime guides describe V3 file admission,
publication, recovery and the SQL catalog.

## Build and publish

Install CMake 3.25 or later, Doxygen and Graphviz, then run from the repository root:

```sh
cmake -P scripts/build-pages.cmake
```

The local preview is `build/pages/index.html`. The generator builds a complete
candidate in a private staging directory. It validates the required pages
before replacing the existing site, so readers can keep using the last
generated site while a candidate builds. A successful replacement also drops
pages absent from the candidate. A reported generation failure removes the
private workspace. If promotion and restoration both fail, the publisher
reports the directory that holds the previous site. Verify executable examples
through the native database build and installed-package smoke test.

The generated API copy uses a plain-text `GlifiStore` heading. Doxygen also uses
that heading as a navigation-tree label, so it must not inherit the README
wordmark image. The source README keeps its wordmark; the generated title and
sidebar use text. The navigation tree remains enabled. Repository-relative
README links lead to the selected source revision on GitHub, including links
to specific headings. The homepage's source-document links use that same
revision. Absolute links in the README and design guides retain their written
destinations.

The `pages.yml` workflow builds on pushes to `main`, pull requests and manual
dispatch. Only `main` can deploy, using the `github-pages` environment and Pages
and OIDC permissions scoped to the deployment job. Select **GitHub Actions** as
the publishing source in repository **Settings → Pages**. Each deployed homepage
links to the exact source commit; no generated site is committed to the repository.
Third-party action revisions are pinned, and the workflow logs the Doxygen and Graphviz versions.

Check the workflow result and public site after publication. Confirm that the
homepage identifies the embedded relational prototype. Open the first-session
example, the API pages for `glifistore::Database` and `glifistore::Transaction`,
the runtime and schema diagrams, and the linked source documentation.

## Language statistics

The database, native tools and tests are C++23. `.gitattributes` excludes CMake and
shell support files from the language bar with `linguist-detectable=false`, and
marks documentation, assurance evidence and grammar inputs as documentation.
Those files retain their normal contents and syntax highlighting. No source is
reclassified as C++ merely to change the displayed percentage.

GitHub computes language statistics in a
[background job](https://github.com/github-linguist/linguist/blob/main/docs/how-linguist-works.md).
A successful push may precede the visible update to the repository language bar
and languages API.

## Traceability and limits

This publication configuration supports **GFS-REPO-001** and the containment of
**GFS-HAZ-004**, as recorded in [the project record](../../engineering/project.json).
The current [verification status](../status.md) and [assurance approach](../assurance.md)
remain authoritative for claims. Publishing API references does not close an
assurance gate or qualify behavior, performance, durability or any platform.

See the [publication verification record](../../engineering/evidence/github-publication-2026-11-29/README.md)
for the initial correction of stale Pages output and language metadata.
