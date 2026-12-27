# ADR 0002: SQL:2023 authority and deterministic verification

- Status: accepted engineering direction; runtime conformance remains planned
- Date: 2026-11-29
- Authority: explicit maintainer request for the latest SQL standard, official grammar and deterministic tools
- Applies to: SQL grammar provenance, conformance claims, generation and behavioral verification
- Amends: [ADR 0001](0001-relational-htap-reset.md)

## Decision

Use the latest published SQL edition, **ISO/IEC 9075:2023 (SQL:2023)**, together
with published corrigenda applicable to each adopted part. A committee draft is
not a replacement normative baseline. The initial references are SQL/Framework
(part 1), SQL/Foundation (part 2) and SQL/Schemata (part 11). Their editions and
correction state must be recorded explicitly rather than tracking a moving URL.

Target complete Core SQL conformance, followed by explicitly selected optional
features and parts. Maintain a clause/feature matrix that distinguishes planned,
implemented, verified and excluded behavior. Do not invent ISO feature identifiers
from a feature's informal name. Map them against the complete normative text.

The target default SQL mode is standards-oriented. Extensions such as physical
`STORAGE` clauses belong to a separately identified opt-in dialect. Existing aliases
and behavior require review against the normative text before classification or
removal. This ADR does not activate a new runtime mode, change accepted syntax,
alter identifier handling or claim that the current SQL subset conforms to Core.
Those implementation changes require their own linked compatibility decisions and
proofs.

## Official grammar source

Use the official ISO digital grammar artifact for SQL/Foundation edition 6:

<https://standards.iso.org/iso-iec/9075/-2/ed-6/en/ISO_IEC_9075-2%28E%29_Foundation.bnf.xml>

This artifact is BNF represented in XML, rather than a directly consumable `.ebnf`
file. Its opening notice permits SQL implementors to use it when generating
parsers. Preserve the downloaded bytes and upstream notice. Record provenance,
SHA-256 and interpretation limits in [the source manifest](../../grammar/iso/manifest.json).

The artifact has 1,758 production definitions and 38 `seeTheRules` markers.
These markers refer to textual rules that a context-free grammar alone does not
implement. The file's edition identifies the SQL:2023 generation; application of
the 2026 corrigendum to these particular bytes is **not verified**. Its public
availability and hash do not prove that all corrections or semantic rules are
present.

The existing `grammar/sql.ebnf` remains a repository-owned prototype subset. It
must not be labeled an official ISO grammar or treated as an equivalent replacement
for the XML source. The new audit tool inventories the official source and its
unresolved semantic markers; it is not a complete SQL parser generator. Any future
XML-to-IR/EBNF transformation must retain production provenance and fail on
unsupported constructs instead of silently dropping them.

## Determinism and confidence

Treat these as separate properties with separate acceptance evidence:

1. Reproducible generation and builds within a recorded toolchain/environment.
2. SQL results and diagnostics that meet the specified semantic contract.
3. Replayable test execution with controlled clock, entropy, I/O and scheduling.
4. Invariants proved or exhaustively checked within an explicit model and bounds.

A repeatable implementation can repeat the same defect. A parser generated from
official syntax does not establish correct binding, execution, isolation or
durability. Verification must include independently reviewed expected results and
models. Other database engines are comparison tools, not the normative authority.

SQL does not impose a total output order without an adequate `ORDER BY`; concurrent
transactions need not have the same winner on every run. Approximate numeric
reductions need an explicit reproducibility policy. Production file identities
may use entropy even when tests inject deterministic identities. Preserve these
distinctions in API contracts and tests.

No unconditional zero-defect, universal hardware or arbitrary-failure guarantee is
adopted. Strong guarantees must name assumptions, supported scope and retained
evidence. This decision does not assign a DAL, qualify tools, establish MC/DC or
confer DO-178C certification.

See the [conformance and determinism contract](../spec/sql-conformance.md) for
acceptance work and [assurance](../assurance.md) for evidence discipline.

## Normative publication references

- [SQL/Framework, ISO/IEC 9075-1:2023](https://www.iso.org/standard/76583.html)
- [SQL/Foundation, ISO/IEC 9075-2:2023](https://www.iso.org/standard/76584.html)
- [SQL/Foundation Cor 1:2026](https://www.iso.org/standard/93691.html)
- [SQL/Schemata, ISO/IEC 9075-11:2023](https://www.iso.org/standard/76586.html)
- [SC 32 catalogue, including published corrigenda and subsequent drafts](https://www.iso.org/committee/45342/x/catalogue/)
