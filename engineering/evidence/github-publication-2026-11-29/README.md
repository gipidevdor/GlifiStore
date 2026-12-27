# GitHub publication verification — 2026-11-29

Scope: **GFS-REPO-001**, publication configuration, and **GFS-HAZ-004**, stale public
claims. No database, persistence, transaction or recovery contract changes. No
assurance gate is closed by this record.

Repository lifecycle note: the owner deleted the original GitHub repository on
2026-11-29 and the repository was recreated with a new identity. The Actions run
URLs in this historical record are no longer available. The retained logs still
record observations from the original repository; current verification belongs
to the replacement repository. See the [recreation record](../github-recreation-2026-11-29/README.md).

## Observed failure

At the start of this correction, the default branch was
`82ff1d6df0b4a247df8ad8b6319984f250523d8f`. It contained the C++23 relational
prototype but no Pages workflow or site generator configuration. The Pages API
reported `build_type: workflow`; the last recorded deployment was from
2026-11-21, revision `ddefeb495eb1b99179820e3d4a03b0d536a0f9d9`. The public
homepage still identified a "C++23 key-value engine".

The languages API still reported C++, Python, Shell, Erlang, Ruby, Perl, Go,
CMake, C, TLA, Makefile and Tcl, despite those former implementation files no
longer being present in the default-branch tree. The correction adds explicit
Linguist exclusions for build support and documentation; it does not relabel
other languages as C++ or rewrite repository history.

## Local verification

Environment: macOS arm64, CMake 4.5.0, Doxygen 1.18.0, clang-format 21.1.8,
actionlint 1.7.12. An isolated checkout of the base revision kept concurrent SQL
development out of this publication change. `SOURCE_SHA256SUMS` identifies the
publication sources checked; `SHA256SUMS` covers the retained logs.

Commands:

```sh
scripts/dev.sh format
scripts/dev.sh format-check
cmake -DSOURCE_REVISION=82ff1d6df0b4a247df8ad8b6319984f250523d8f -P scripts/build-pages.cmake
actionlint .github/workflows/pages.yml
git diff --check
```

The formatter was selected through `CLANG_FORMAT` from the existing pinned
toolchain. Both formatter modes passed for 36 unchanged native source files.
Doxygen completed without warnings and actionlint accepted the Pages workflow.
See [local-checks.log](local-checks.log).

An ad hoc HTML/link inspection checked the generated homepage, `Database` and
`Transaction` API pages, all 4,405 generated local page/asset links and 17 source
documentation links at the declared source revision. A second generation removed
an obsolete-output sentinel and produced an identical homepage hash. An invalid
source SHA was rejected before replacing the last successful preview. Git
attribute checks confirmed the intended CMake/shell exclusions and documentation
classification. See [content-checks.log](content-checks.log).

The native runtime was unchanged; this record does not claim a new database test
campaign. Existing native verification remains scoped by its own records.

## Deployment and residual limits

The workflow rebuilds the site for every push to `main`, checks pull requests
without deploying them, and publishes only through the `github-pages`
environment. Each deployed homepage records its own source revision. GitHub
Actions and the public site must be checked for that revision after pushing;
local generation alone does not establish successful deployment.

The initial correction was deployed successfully from
`ab1a6847c43cdfa5bb893c7b39b1fde7998733bc`:

- [Documentation build and Pages deployment](https://github.com/gipidevdor/GlifiStore/actions/runs/46274058684): passed.
- [Native macOS verification](https://github.com/gipidevdor/GlifiStore/actions/runs/46274058724): passed.
- Public homepage, `Database` and `Transaction` references: HTTP 200 and current
  relational prototype identity; see [deployment checks](deployment-checks.log).
- Browser inspection confirmed the updated rendered homepage and source links.

The hosted generator was Doxygen 1.15.0. Generated API filenames differ from the
local 1.18.0 generator, so hosted checks followed links from the hosted class
index. The deployment check still observed the previous cached language counts;
it does not claim that GitHub had completed language recomputation.

GitHub language recomputation is asynchronous, and its completion time is outside
this configuration's control. Doxygen references expose current declarations,
including undocumented headers; they are not proof of implementation correctness,
platform qualification, performance, durability or certification. Source design
documents and evidence are intentionally linked on GitHub rather than copied into
a separately maintained web edition. Historical key-value documentation URLs
are not retained as current API references.

Generated HTML and the temporary checkout are regenerable and removed after
verification. Retained logs, manifests and documentation remain in the repository.
