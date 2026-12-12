# Project governance

GlifiStore is currently a maintainer-led open-source project. The repository owner,
[@gipidevdor](https://github.com/gipidevdor), is the maintainer and has final authority
over project scope, repository permissions, merge decisions and releases. The
[CODEOWNERS](.github/CODEOWNERS) file identifies the current review owner; it does
not by itself enforce branch protection or independent verification.

There is currently no governing board, formal voting process or independent
verification team. Contributors can propose changes and review work without being
granted repository write access.

## Decisions and review

Routine changes are discussed in issues and pull requests. For substantial design
work, describe the problem, alternatives, contracts, acceptance criteria and
verification plan before implementation. Record accepted architectural decisions
under `docs/adr/`.

Changes to persistence, commits, snapshots or recovery require an ADR and updated
traceability under the [engineering guidance](AGENTS.md) and
[assurance approach](docs/assurance.md). The maintainer considers evidence and
review feedback, records the decision in the relevant issue, pull request or ADR,
and may defer or decline work that does not fit the current scope.

Contributors should resolve disagreements through concrete examples, specifications
and tests. If consensus is not reached, the maintainer records the chosen direction
and material tradeoffs. Conduct concerns follow the
[code of conduct](CODE_OF_CONDUCT.md).

## Stewardship and continuity

Repository write access is granted by the owner based on contribution history,
review judgment and project needs. Changes to maintainership, decision authority
or ownership should update this file and CODEOWNERS so the public record stays
accurate. No succession arrangement is currently established.

## Releases and assurance claims

Only the maintainer authorizes releases. Release descriptions must distinguish
verified behavior from planned features, cite relevant evidence and state known
compatibility limits and residual risks. Development versions do not imply stable
API, SQL or persistence compatibility.

Passing checks, an approved pull request or a published release do not establish
DO-178C certification, an assigned DAL, independent verification or qualified
durability. Project claims remain bounded by the retained evidence and open gates
in [docs/status.md](docs/status.md).
