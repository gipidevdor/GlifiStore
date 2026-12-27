## Problem and resulting behavior

Describe the concrete problem and what changes for users or contributors.
Link the issue, specification, or requirement when applicable.

## Verification

List the exact commands run, their outcomes, and material limitations.
For behavior changes, link the regression tests and retained evidence.

## Review checklist

- [ ] The change follows [CONTRIBUTING.md](https://github.com/gipidevdor/GlifiStore/blob/main/CONTRIBUTING.md) and the C++23 code style.
- [ ] I ran `scripts/dev.sh format` and `scripts/dev.sh format-check`.
- [ ] Relevant tests and assurance metadata checks pass, or failures are explained above.
- [ ] Requirements, specifications, evidence, and residual risks are updated where affected.
- [ ] Persistence, commit, snapshot, or recovery contract changes have an ADR, or this is not applicable.
- [ ] Documentation and changelog describe the resulting behavior without unsupported performance, durability, or certification claims.

## Risks and compatibility

Describe any API or format impact, remaining risks, and how the change can be
reverted. Write `None identified` when appropriate.
