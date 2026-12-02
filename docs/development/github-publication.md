# GitHub language statistics and documentation publication

GitHub Pages publishes the product site at
<https://gipidevdor.github.io/GlifiStore/> and the current README and public C++
reference under `/api/`, alongside diagrams of the runtime, catalog, commit and
file layout. The specifications, roadmap and verification records are linked to
their source revision on GitHub.
They describe the relational HTAP prototype; the former key-value documentation
and its evidence do not describe this implementation.

## Build and publish

Install CMake 3.25 or later, Doxygen and Graphviz, then run from the repository root:

```sh
cmake -P scripts/build-pages.cmake
```

The local preview is `build/pages/index.html`. The generator removes its previous
output before rebuilding, so deleted public APIs cannot survive a later build.
It does not build the database or establish that a documented API is correct.

The generated API copy uses a plain-text `GlifiStore` heading. Doxygen also uses
that heading as a navigation-tree label, so it must not inherit the README
wordmark image. The source README keeps its wordmark; the generated title and
sidebar use text. The navigation tree remains enabled.

The `pages.yml` workflow builds on pushes to `main`, pull requests and manual
dispatch. Only `main` can deploy, using the `github-pages` environment and Pages
and OIDC permissions scoped to the deployment job. Select **GitHub Actions** as
the publishing source in repository **Settings → Pages**. Each deployed homepage
links to the exact source commit; no generated site is committed to the repository.
Third-party action revisions are pinned, and the workflow logs the Doxygen and Graphviz versions.

Check the workflow result and public site after publication. Confirm that the
homepage identifies the embedded relational prototype, that API pages include
`glifistore::Database` and `glifistore::Transaction`, that the runtime and schema
links open their diagrams, and that source documentation links resolve. Older key-value URLs are not preserved as current documentation.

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
