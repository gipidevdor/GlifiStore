# Official BNF structural intermediate representation

- Status: implemented
- Requirements: GFS-ISO-GRAMMAR-001, GFS-GRAMMAR-001, GFS-SQLSTANDARD-001, GFS-DETERMINISM-001
- Input: [pinned SQL/Foundation BNF XML](../../../grammar/iso/manifest.json)
- Composition: [SQL conformance](../sql-conformance.md) and [frontend tooling](frontend-tooling.md)

The tool admits the existing bounded, UTF-8 ISO BNF XML vocabulary. Audit
mode produces its existing syntax inventory. Import mode produces a
versioned JSON Lines structural representation in source order. The normal
build authenticates the input with the pinned byte count and SHA-256 before
calling either mode. Direct tool invocations accept controlled fixtures and
leave source authentication to the caller.
The wrapper uses independent private work directories and publishes complete
files only after reproduction and inventory checks succeed. Each rename
publishes one file. A failed rename can leave a complete mixed generation, and
verification mode checks both public files without replacing them.

## Data, state and transitions

The state contains the source bytes, a byte cursor, the bounded XML
reader stack, the audit inventory and, in import mode, a vector of IR nodes.
A node stores its kind, parent ordinal, half-open source byte span, known
attributes and optional decoded text. Root has no parent. Children are
ordered by ordinal. Source positions are byte offsets into the exact submitted
artifact. The JSON Lines header records the source byte count, node counts by
kind and the open obligations.

| Transition | Guard and effect |
| --- | --- |
| start → admitted | A bounded read succeeds and UTF-8/XML characters validate. The same XML, nesting, attribute and node limits apply in both modes. |
| admitted → reading | Accept the supported XML prologue, inert DTD declarations and the grammar root. No external resources or entity definitions are consulted. |
| reading → reading | Validate element, context and attributes. Collect its inventory entry, and in import mode append its typed node. Complete its byte span after validating its close. |
| reading → reading | Decode builtin/numeric character references once. Normalize literal XML CRLF/CR in character data to LF. Preserve all terminal and keyword characters, including whitespace. Ignore container whitespace and store significant container text as an ordered opaque marker. |
| reading → checked | The whole document was consumed and at least one BNF definition was recorded. Duplicate names, unsupported XML/vocabulary and malformed input reject. |
| checked → emitted | Render the current audit report or serialize the checked ordered structure. Source bytes, format version and mode determine the output bytes. |
| any → failed | Exit nonzero for read, parse, render or output failure. A parse rejection emits no artifact. |

## Representation and invariant obligations

- Each validated element becomes exactly one typed IR node. Definitions,
  body, alternatives, optional groups, groups, references and postfix
  repetition retain ordered boundaries. Definition names and predicative
  attributes, reference name and part/standard attributes, and terminal
  Unicode annotations are preserved. Keyword and SQL/JSON keyword kinds are
  distinct. A repetition marker retains its preceding position for future
  lowering.
- Syntax-rule markers, alternative delegation, significant container text and
  bold text are explicit kinds. External and missing references remain
  unresolved and carry a classification. Predicative rules, annotations and
  other normative semantics are preserved as evidence for later lowering.
- Every non-root node has an earlier parent that encloses its source span.
  Rendering uses stable field order, source-ordered nodes and ordered
  attribute names. Comments and layout whitespace have no IR node. Literal
  text uses UTF-8. No locale, paths, clock or ambient network data determines
  the output.
- Import mode retains at most one node per validated element and one node
  per significant container text run. The 1 MiB source and 100,000 element
  limits also bound decoded text and the additional text-run count. The
  audit path need not allocate the structure.
- Completeness means each admitted XML construct has a defined IR treatment.
  The resulting structure leaves grammar lowering, parser equivalence,
  normative semantics and corrigendum mapping open. Neither successful
  import nor byte-identical regeneration closes SQL conformance.

## Refinement witnesses

Use a manually specified fixture to check ordered nesting, source offsets,
reference classification, text decoding, repetition and unresolved markers.
Keep the existing rejection corpus and audit behavior. Compare separate
generated output files byte for byte. Check the pinned artifact's counts
against independently enumerated vocabulary occurrences and the existing
inventory. The checks cover concrete input and do not prove equivalence of
later generated parsers.
