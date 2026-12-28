# Documentation naming policy

- Status: **[P] reviewed contract**, recorded before the publication check on
  2026-11-29. Review accepts DOC-1 through DOC-3 and rejection before generation.
- Scope refinement: include the owned textual inputs to the branded site and
  Doxygen in the same prepublication check. Review follows the files read,
  copied and rendered by the Pages script and its Doxygen configuration.
- Requirements: GFS-REPO-001, GFS-VERIFY-001, GFS-MODEL-001.
- Authority: maintainer documentation direction and `AGENTS.md`.
- Implementation: `scripts/check-documentation.cmake`, `scripts/build-pages.cmake`,
  `scripts/generate-pages.cmake` and `scripts/doxygen-navigation.cmake`.
- Tests: `documentation_policy` runs `cmake/CheckDocumentationPolicy.cmake`.

## State, scope and transitions

The single invocation owns a resolved repository root, a sorted source path
inventory and transient file contents. Its states are `requested`, `inventory`,
`checking`, `accepted` and `rejected`; it has only a read-only check mode.

Inventory all current Markdown files, including untracked files and hidden
documentation directories. The same inventory includes these publication inputs:

- HTML, CSS and plain text under `site/`, including `llms.txt`.
- The stylesheet, Doxygen pages and diagram sources under `docs/doxygen/`.
- SVG under `docs/assets/` and the Doxygen configuration template.
- Public `.hpp` headers under `include/`, which Doxygen renders into the API
  guide and source browser.
- `examples/quickstart/main.cpp`, which the first-session guide includes
  directly so its displayed sample and the installed-package witness share
  one source.

Match extensions without case distinction. Exclude root `.git`, `build` and
`.tools` trees and the retained `tests/sql_logic/upstream` source tree. Raw
logs, private native source, binary assets and provenance JSON keep their
original contents. The root-relative paths and textual contents in the published
source inventory must describe the external reference engine generically.
Match its excluded product name without case distinction.

Visit each directory with one CMake glob and apply exclusions before descending.
The minimum CMake release matches dot-prefixed names with `*` and omits the
special entries `.` and `..`. The per-directory results are already unique and
lexicographically ordered. Keep the final global sort because recursive
encounter order can differ from the diagnostic order. Verify single-dot and
double-dot prefixes, hidden subdirectories and competing diagnostics.
[CMake file command](https://cmake.org/cmake/help/v3.25/command/file.html#filesystem) ·
[CMake 3.25 glob implementation](https://github.com/Kitware/CMake/blob/v3.25.0/Source/kwsys/Glob.cxx) ·
[Sorting and deduplication](https://github.com/Kitware/CMake/blob/v3.25.0/Source/cmFileCommand.cxx#L764-L766)

| Event and guard | Effect and successor |
| --- | --- |
| Request with an existing directory root | Resolve the root and enumerate admitted paths; enter `inventory`. |
| Invalid root, unsafe symlink, malformed path or empty document inventory | Report the offending input and fail; enter `rejected`. |
| Valid sorted inventory | Read each document and check its relative path and contents; enter `checking`. |
| Excluded product name in a document path or contents, or a read failure | Report the document and fail; enter `rejected`. |
| All admitted documents pass | Report the checked count and return success; enter `accepted`. |
| Pages publication request | Complete this check before discovering the generator or changing generated output; rejection stops publication. |

## Accepted performance report publication

The Pages candidate owns a private Doxygen input page for the latest accepted
benchmark campaign. Admission follows the first entry in the retention registry,
whose order is the publication order. The registry directory must be a real,
root-relative evidence directory with an admitted single-component name. The
latest campaign's `results.md`, when present, is a checked Markdown source in the
same documentation inventory. Read it once, assign the stable performance report
page identity, and resolve its relative evidence links against the exact selected
Git revision. When a campaign retains its narrative in `README.md` instead, the
generated page links to that original report. Reject an unsafe or missing source
before Doxygen generation. The original source and raw evidence stay immutable.

The candidate must contain both the Performance overview and the complete report
page before it can replace the existing site. The overview's dated baseline can
refer to a specific immutable observation while the generated report follows the
latest accepted campaign. For `B` bytes of report text, staging performs bounded
linear text traversal, uses O(B) private text and output, and does not copy trial
databases, executables or raw observations into the site. Review of this extension
requires the existing naming gate, path admission, selected-campaign identity,
navigation links, rendered complete report and failure-before-publication checks.

## Invariants, review and limits

- **DOC-1:** acceptance requires a nonempty complete inventory for the declared
  scope; generated output, dependencies and exact upstream source stay excluded.
- **DOC-2:** the check never modifies, renames or repairs an input. It has no
  ignore file or switch that weakens the prohibited-name match.
- **DOC-3:** generation cannot proceed after a rejected check. A previous pass
  is not cached as authority for later changed document contents.
- **DOC-4:** each declared text input to the branded site or Doxygen is checked
  under the same filename and contents rule as Markdown.

Review maps inventory exclusions and path admission to DOC-1, read-only matching
to DOC-2, and the leading Pages dependency to DOC-3. Match the declared
publication paths against the Pages and Doxygen input lists for DOC-4.
Verification witnesses include clean text, mixed-case prohibited text and
filenames, untracked nested documents, excluded raw inputs, empty inventory,
unsafe symlinks, and preserved output on rejected publication. Successful
bounded witnesses are not a formal refinement proof or qualified tool evidence.

The source tree must remain stable during an invocation. The extended filter
adds only a fixed set of path tests to the existing inventory traversal. For
`P` bytes of admitted paths and `T` bytes of their text, matching takes
`O(P + T)` time after the sorted inventory is built. Successful checking must
read all admitted text. The check retains one file's contents at a time in
addition to the sorted path inventory. The source check does not interpret
HTML entities or assert equivalence with every possible generated document.

## Pages publication

The publisher progresses through `source-check`, `generate`, `ready`,
`install` and `accepted` or `failed`. Owned state includes a fresh staging
directory, the generated candidate site and any prior site moved aside during
installation. Each invocation generates diagrams, the first-session and
design guides, API pages and branded assets in its private directory. The
generated first-session page is required before installation. The prior site
stays readable throughout generation. A failed check, generator, asset copy
or required-page validation returns failure and leaves that site in place.
Run candidate generation in a child CMake process so its exit status covers
file operations as well as generator commands. The parent owns the stage and
removes it on a reported failure before installation.

### Product page and documentation entry points

The public root has one HTML page. Its local links lead to the first query,
the architecture summary, the generated reference and a plain-text Markdown
index at `llms.txt`. The product page, commands and navigation work without
scripts. An optional copy action starts hidden. With clipboard support, a
user activation may write only the visible example text. While pending it
ignores further clicks. Report success only after completion. On rejection
leave the example selectable and offer manual copying. Never read the
clipboard, run a command, retry automatically or send the text over the network.

In `generate`, require the landing page, its stylesheet, mark, favicon and
illustration, the API footer and the dedicated Doxygen main page in the
checked guide tree. Stage that page once under the same link rules as the
book and append the source note. The repository README remains independently
readable. The site, guide and text index share one revision. A local preview uses
`main`. CI supplies the validated full commit ID. Preserve historical links.

Read the checked `site/llms.txt` as data. Require the product heading and at
least one source link. Each `- ` list item selects a file in this checkout
through an absolute raw URL on the project's main branch. Admit only simple
path components without traversal. The inventory has already rejected
symlinks outside the excluded trees. Reject excluded paths and missing files
before generation can reach `ready`. Substitute the revision only in the
repository URL prefix and write the result into the private candidate. Never
fetch a URL. An invalid or absent input leaves the prior site untouched.

For T index bytes and L list items, the line pass requires O(T) text work,
O(T) private text and output and O(L) filesystem checks, plus path resolution.
The source must remain stable through staging. Review the shared guide input,
the absolute link grammar and the text inventory together. Exercise missing,
malformed and redirected inputs, preview and revision publication, unchanged
source bytes and last-good output. Local existence cannot establish remote
availability. Rendering, manual selection and clipboard permission depend on
the browser and are outside the generator's guarantees.

### Generated navigation

Before `ready`, reconcile two optional Doxygen index shapes observed in
1.18. A crawler or file-tree link to a grouped enumerator can name its declaring header
even though the anchor lives on the group page. Redirect only that fragment
when the header lacks the anchor and the known group owns it. A single-letter
enum index can emit a jump link without a matching heading. Supply the
missing ID on that index only. Preserve existing anchors, skip absent indexes
and never derive a filesystem path from generated HTML. Only the private
candidate may change. Test missing and existing anchors and other generator
shapes. A second pass must produce identical bytes.

For A bytes in the selected generated files and E grouped enumerators, the
compatibility pass reads O(A) bytes with O(A) working space. Checking and
replacing each fragment can take O(A × (1 + E)) text work. The inputs are a
fixed set of project API outputs. No bound on Doxygen itself or promise of
repairing arbitrary HTML follows from these two cases.

### Reading and navigating the generated reference

The browser owns the document, expandable project tree and optional page
outline. Opening a branch inserts its visible children in reading order.
Closing it removes those rows from focus and layout. Each visible label must
fit its own row, including wrapped lines, independently of the disclosure
control. A link must still target the original section in the document.
The outline must not duplicate a heading's target or create nested links.

Give the generated stylesheet link a cache key derived from the staged
`api.css` bytes. Preserve the file path so older pages keep working. Update
only the matching stylesheet element, leave unrelated links intact and make
repeated processing idempotent. Inspecting the flat generated HTML directory
takes linear time in total page and stylesheet bytes and one page of working
space. Never follow a symlink out of the candidate.

At narrow widths, release the outline's column first, then the project tree.
When the window widens, restore usable widths even if Doxygen saved a
collapsed size. A drag may resize a pane within its bounds. The document
and visible panes occupy disjoint columns. Scrolling long lists stays local.
Check the generated book, performance guide and API in a browser before
deployment. Exercise expansion, wrapping and a desktop–mobile–desktop resize.
A successful generator run alone cannot verify the rendered geometry.

### Architecture book publication refinement

The candidate owns copies of the Markdown and Doxygen module sources in the
guide tree, including the architecture book and each of its chapters. Stage
only checked guide sources, preserving relative paths, page identities,
section anchors and contents except for links to
this repository's `blob/main/` and `tree/main/` paths. Resolve those links
against the selected source revision, leaving explicitly pinned historical
links intact. A preview uses `main` and identifies the possibility of local
changes on the API homepage. Doxygen consumes each guide and module definition
once, from the staged directory. Public headers retain their existing input
paths. No proof, benchmark or source artifact is regenerated by this
link substitution.

Extend the candidate's required-page guard to the book landing page and every
declared chapter. Each authored DOT figure uses the existing checked Graphviz
generation path and its SVG is an input to Doxygen. The required-page and
figure inventories must both be present in the generated candidate.
Generation failure, a missing chapter or a missing rendered figure keeps the
publisher in `failed` before installation. The same
ownership, cleanup and restore rules govern all book pages. For G guide bytes
and D rendered diagram bytes, the added staging work and space are O(G), plus
the diagrams' generation and O(D) output. Graphviz and Doxygen retain their
own processing costs. Review the guide inputs against DOC-4, the fixed
chapter and figure inventories against the book's contents, and the staged
link transformation against the selected commit. Verify the prior site
survives a missing chapter or figure, and that published links use the chosen revision
while immutable historical links remain intact.

After generation and validation, acquire the installation lock under the
build tree. Move any existing site to the candidate workspace, then rename
the complete candidate to `build/pages`. On failure to install, attempt to
restore the old site. If restoration fails, report its retained path. Release
the lock and remove the private workspace once installation succeeds or the
old site is back in place. A symlink or regular file at the public output path
is rejected before moving it. Retain the workspace if it still contains the
only copy of the previous site after a failed restore.

The lock serializes cooperating publishers. The two directory renames can
briefly leave the public path absent, and a process interruption between them
can require restoring the retained directory. The publication contract covers
reported failures during normal operation. Two complete site trees may coexist
while generation or installation is in progress, with no second copy of either
tree required for promotion. Verify stage removal after a generator error,
missing required output, missing asset and invalid publication destination.
Check the prior output bytes after each reported failure and replacement of
obsolete content after a successful publication.
