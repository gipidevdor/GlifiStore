# Documentation naming policy

- Status: **[P] reviewed contract**, recorded before the publication check on
  2026-11-29. Review accepts DOC-1 through DOC-3 and rejection before generation.
- Authority: maintainer documentation direction and `AGENTS.md`.
- Implementation: `scripts/check-documentation.cmake` and
  `scripts/build-pages.cmake`.

## State, scope and transitions

The single invocation owns a resolved repository root, a sorted Markdown path
inventory and transient file contents. Its states are `requested`, `inventory`,
`checking`, `accepted` and `rejected`; it has only a read-only check mode.

Inventory all current Markdown files, including untracked files and hidden
documentation directories. Exclude only root `.git`, `build` and `.tools` trees
and the retained `tests/sql_logic/upstream` source tree. Raw captured logs,
native source and provenance JSON are separate technical inputs. Their original
contents are not rewritten by this policy. Root-relative documentation paths and
Markdown text must omit the excluded external reference-engine product name,
matched without case distinction. Describe that engine generically.

| Event and guard | Effect and successor |
| --- | --- |
| Request with an existing directory root | Resolve the root and enumerate admitted paths; enter `inventory`. |
| Invalid root, unsafe symlink, malformed path or empty document inventory | Report the offending input and fail; enter `rejected`. |
| Valid sorted inventory | Read each document and check its relative path and contents; enter `checking`. |
| Excluded product name in a document path or contents, or a read failure | Report the document and fail; enter `rejected`. |
| All admitted documents pass | Report the checked count and return success; enter `accepted`. |
| Pages publication request | Complete this check before discovering the generator or changing generated output; rejection stops publication. |

## Invariants, review and limits

- **DOC-1:** acceptance requires a nonempty complete inventory for the declared
  scope; generated output, dependencies and exact upstream source stay excluded.
- **DOC-2:** the check never modifies, renames or repairs an input. It has no
  ignore file or switch that weakens the prohibited-name match.
- **DOC-3:** generation cannot proceed after a rejected check. A previous pass
  is not cached as authority for later changed document contents.

Review maps inventory exclusions and path admission to DOC-1, read-only matching
to DOC-2, and the leading Pages dependency to DOC-3. Verification should witness
clean text; mixed-case prohibited text and filenames; untracked nested documents;
excluded raw inputs; empty input and unsafe symlink rejection. Successful bounded
witnesses are not a formal refinement proof or qualified tool evidence.

The source tree must remain stable during an invocation. Inventory and work grow
with its finite size; no process-memory or wall-clock bound is claimed. This
editorial check neither verifies SQL behavior nor qualifies recorded evidence.
