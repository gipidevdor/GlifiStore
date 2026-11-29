# Official SQL grammar source

`sql-foundation-2023.bnf.xml` is an unmodified digital grammar artifact from the
[ISO Standards Maintenance Portal](https://standards.iso.org/iso-iec/9075/-2/ed-6/en/ISO_IEC_9075-2%28E%29_Foundation.bnf.xml).
It uses ISO's BNF XML vocabulary, rather than the local `grammar/sql.ebnf` notation.
Its opening notice permits SQL implementors to use the grammar when generating
parsers. Preserve that upstream notice and the artifact bytes.

`manifest.json` records the edition-6 source URL, byte count, SHA-256 fingerprint
and expected structural inventories. The build verifies the pinned bytes offline
and reproduces `generated/sql-standard-audit.json` and
`generated/sql-standard-ir.jsonl` across independent input and output paths.

The versioned IR contains 15,265 source-order nodes, including 1,758 named
productions, 4,427 references and 38 markers for normative syntax rules.
Each node records its parent and source byte span. Defined constructs retain
their attributes, terminal text and ordered children. The normative rules
referred to by the markers remain a separate source. [IR contract](../../docs/spec/models/official-grammar-ir.md)

The selected normative target is SQL:2023 with published corrigenda, including
[SQL/Foundation Cor 1:2026](https://www.iso.org/standard/93691.html).
Application of that corrigendum to this downloaded XML has **not been verified**;
its edition-only URL must not be treated as a revision or correction guarantee.

The existing runtime parser remains an explicitly limited prototype. This import
is the authoritative grammar input for the planned generation pipeline, not a claim
that the runtime already implements this whole grammar. See
[SQL conformance](../../docs/spec/sql-conformance.md).
