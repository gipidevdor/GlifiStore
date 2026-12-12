# Versioning and release process

GlifiStore currently has a development line, not a stable relational product.
The CMake version is a package identifier; it does not close an assurance gate.
There is no fixed release cadence or long-term maintenance commitment.

## Version and compatibility policy

Use `MAJOR.MINOR.PATCH` for package versions and `vMAJOR.MINOR.PATCH` for release
tags. Experimental snapshots can use prerelease suffixes on their tag, such as
`v0.1.0-alpha.1`, while CMake retains its numeric package version. Mark such GitHub
releases as prereleases and state their tested scope.

While the major version is zero, API, ABI, SQL behavior and on-disk compatibility
may change. Reviewers must still identify breaking changes explicitly. CMake's
`SameMinorVersion` package check is a version-selection rule, not proof of ABI or
database-file compatibility. Rebuild consumers for the selected revision.

Database and WAL format versions are separate from the package version. A change
to persistence, commit, snapshot or recovery contracts requires an ADR, updated
specifications and traceability, and compatibility/recovery tests. State whether
existing files can be opened and what migration or rejection behavior applies.
Do not overwrite a published tag or silently reuse a format version.

## Candidate checklist

The maintainer reviews the exact candidate commit before creating a tag:

- [ ] Update `CHANGELOG.md` with behavior changes, fixes, incompatibilities and
  known limitations. Keep unreleased work distinguishable from published versions.
- [ ] Match the CMake version to the intended package version and review public
  headers, installation exports and the standalone example.
- [ ] Review affected requirement IDs, specifications, hazards and ADRs using the
  [assurance process](../assurance.md). Keep unsupported gates open.
- [ ] Run the pinned formatter and native checks on the candidate. Use the
  [build guide](building.md) for exact build and installed-consumer commands.
- [ ] Run Debug with ASan/UBSan where supported and a separate Release configuration
  using the reusable build tree. Check the full CTest result and installed consumer
  in each configuration; retain logs before reconfiguring or cleaning.
- [ ] Record OS, architecture, compiler, CMake, flags, command lines, source revision,
  results and residual risks under `engineering/evidence/`. Include failing runs
  that explain any fix. CI artifacts expire and must be retained separately when
  they substantiate a release claim.
- [ ] Confirm the candidate's GitHub Actions results and action dependency changes.
  Inspect security reports through the private channel; do not copy embargoed
  details into release notes.
- [ ] Explain the scope of every distributed archive, its exact source commit and
  SHA-256 checksum. Do not label untested platform binaries as supported.
- [ ] Recheck license notices and the current support and security policies.

Passing this checklist can support a clearly labeled experimental prerelease. A
stable or complete-product release additionally requires evidence sufficient to
close the applicable gates in `engineering/project.json`; a checklist alone cannot
do that. Certification, DAL and platform durability must not be inferred.

## Publication and follow-up

Create an annotated tag for the reviewed commit and prepare GitHub release notes
from the changelog. The repository's `.github/release.yml` groups automatically
generated notes by pull request labels; review that draft against the changelog.
Include prerequisites, the supported SQL/API scope, the tested
platform matrix, compatibility decisions, evidence links and unresolved risks.
Review the tag, artifacts and notes before publication. Repository CI performs
verification; it does not automatically publish releases.

After publication, verify the downloadable files and checksums, link the published
version from the changelog and begin a fresh `Unreleased` section. Correct released
code with a new version and tag. Coordinate security disclosure through
[SECURITY.md](../../SECURITY.md).
