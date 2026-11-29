# GitHub repository recreation — 2026-11-29

Scope: repository publication under **GFS-REPO-001** and accurate public claims
under **GFS-HAZ-004**. No database, persistence or SQL contract changes are made by
this operation, and no assurance gate is closed.

The owner deleted the previous `gipidevdor/GlifiStore` GitHub repository after
requesting a fresh repository without the former pull requests and metadata.
The replacement retains the same public URL but has a new repository identity:

- Previous repository ID: `1297187590`.
- New repository ID: `1476755927`.
- Initial republished source: `6e24c2814f219f754f5bdedb8a19bd7170079069`.
- Pushed branch: `main`; no old pull request refs or tags were republished.

The complete current local Git history was preserved. A verified Git bundle and
the previous repository/publication settings were retained outside the source
checkout before deletion. This backup does not reconstruct deleted GitHub PRs,
issues, Actions artifacts or other server metadata.

## Repository verification

[Repository checks](repository-checks.json) record the timestamped initial state:
zero pull requests, issues, tags and releases; a single `main` branch matching the
local source revision; and C++ as the only language reported by GitHub.

The previous public visibility, project description, homepage, topics, merge
settings, issue settings, private vulnerability reporting and Actions permissions
were restored and compared with the saved configuration. GitHub Pages uses the
Actions workflow, enforces HTTPS and restricts the `github-pages` deployment
environment to the `main` branch.

Actions were temporarily disabled during the initial source push so that Pages
could be configured before publishing. The documentation/evidence commit after
configuration triggers normal push-triggered native verification and Pages
publication. Their results are available in the new repository's
[workflow history](https://github.com/gipidevdor/GlifiStore/actions).

## Evidence boundaries

The old repository's Actions run links are historical references and cannot be
used to inspect runs on the replacement repository. Existing retained local logs
and source checksums remain historical evidence with their original scope; see
the note in the [earlier publication record](../github-publication-2026-11-29/README.md).

Formatter checks use clang-format 21.1.8. The [local check log](local-checks.log)
covers formatting and whitespace validation; `SHA256SUMS` covers this campaign's
retained observation files. A successful repository recreation or language count
does not establish runtime correctness, SQL conformance, performance, durability,
platform qualification or certification.
