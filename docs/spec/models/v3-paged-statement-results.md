# V3 paged statement results

This model refines [private SQL row storage](v3-private-sql-rows.md) and
[SELECT ordering](select-ordering.md). Row payloads and encounter coordinates
have separate owners. A statement may retain small payloads in memory.
When the admitted resident allowance is exhausted, a private paged owner
holds the exact projected rows. The caller-visible result includes only
the rows accepted by the statement and its window.

| State | Guard and action | Outcome |
| --- | --- | --- |
| Bind | Check projections, key ordinals, expressions and window arguments in ordinary order | Candidate collection or a checked SQL rejection |
| Collect | Evaluate each projected candidate and its ordinary row, byte and work charges | Complete private projection; evaluate DISTINCT before accepting the next candidate |
| Promote | The resident byte or row allowance is exhausted on an admitted blocking SELECT | Store each accepted row in encounter order and replace its resident payload with a stable frame coordinate |
| Page frame coordinates | The bounded compact key cache does not represent every projected row and the native sort schedule is qualified. Transfer existing frame offsets in encounter order and append later offsets to checked private pages. | Stable ordinals with a fixed resident prefix and checked page windows. |
| Compare | Resolve one candidate and one accepted row, or two accepted rows, from the current owner | Borrow two independent views for the ordinary typed key comparison, with the same debit and NULL rule |
| Sort paged ordinals | Initialize a checked mutable ordinal range with the same encounter order and apply the qualified ordinary comparison schedule. Each move and swap changes only the private ordinal permutation. | The checked output window uses the original tied-key order and comparison charges. |
| Compact BIGINT completion | The qualified compact ordering strategy has settled its sort and final window | Gather the retained coordinates in the same order. A paged destination receives each admitted row before gathering the next. |
| Finish | The membership index is closed and the ordinary sort/slice phase has selected its window | Deliver the final rows in window order to the owning or paged consumer |
| Error or close | A check or private transfer fails, or the statement owner is released | Release the private buffers and scratch descriptors |

Compact completion preserves the comparison schedule and logical debit.
The output transfer begins after those checks settle. The paged
destination owns any partially transferred rows until statement
completion, including on a later checked scratch failure.

Only fields selected by ORDER BY are compared. A bounded compact cache can
retain these fields while the payload is paged. If a TEXT key or many key
cells exhaust that allowance, comparisons resolve the same values through
private pages. The qualified comparison-driven sort receives the same
comparator decisions and initial encounter order, including equivalent keys.
DISTINCT shares the same ordinal namespace across promotion of its frame
owner and ordered membership topology. An accepted
candidate retains its ordinal even when its byte representation changes.
Logical row, cell and work limits apply before publication. Cache hits change
physical I/O only. Scratch I/O, allocation and checked frame failures are
private physical failures.

For N candidates, B bytes of accepted rows, K compared fields and O
returned bytes, the private extent is O(B), with each accepted payload
written once. Ordinal metadata is O(N), restricted by the existing query
row cap. The retained payload is bounded by the resident and comparison
allowances and at most a constant number of checked row frames. On a
cache miss a comparison reads at most two frames. Sorting still performs
O(N log N) comparisons and membership uses a bounded balanced tree with
O(log N) comparisons per candidate. Include TEXT bytes compared, admitted
physical reads and output bytes independently. The final owning API must
allocate O(O) output, while a paged consumer can read one bounded batch.

## Group representatives

A cursor COUNT group retains one representative per SQL key equivalence
class and one count per ordinal. The comparator resolves the next ordinal
against the current cursor row. When the existing tree insertion reports a
new key, the cursor copies the representative once into its private owner
and advances the next ordinal. The same key cells and representation of an
equal first key survive the transition, including signed zero and NULL.
An I/O error discards the private key owner and its tree together.

The scratch key extent is bounded by the projected key bytes of unique
representatives plus one bounded record header per representative. An
admitted key contains each bound source coordinate once, so its payload
belongs to the catalog byte allowance. The qualified large route uses
the [paged grouping topology](v3-paged-grouping.md), with one private
cell per group entry and separate count metadata. Small or unqualified
groups can use the native tree. The representative owner admits a small
resident prefix and pages subsequent payload. General GROUP BY uses
source row ordinals and obtains their cells from the source owner's
checked pages.

## Pulling result pages

The public page reader holds one completed SELECT result. Statement
execution uses its existing binding, work and failure guards before the
reader is published. A durable query stages admitted output privately as
it runs, then gives the reader an independent owner and its final labels.
The database and transaction can release their snapshot before the first
page is pulled. A memory-only database preserves its memory-only owner.

Each pull binds to the same immutable output and its current ordinal.
After promotion, the forward-only result owner keeps one checked
byte position for the entire stream. The next frame
position follows from the length of the decoded, checksum-verified
frame. Scratch collection uses exact ordinal indexes when relational
operators require random access.

A pull constructs a complete batch under both a row and byte allowance,
or returns a single row if that row alone crosses the byte allowance.
A row beyond the current batch allowance does not consume its frame.
Only successful delivery advances the position and ordinal. End of
stream returns an empty optional. Closing or moving the reader transfers
or releases its owner and any private files. Rows already delivered keep
independent ownership. A reader follows the caller's single-thread
access contract. Result metadata remains constant beyond its column
labels and page output independent of the number of admitted rows.

The statement entry point applies the same publication contract to
mutations. It allocates the result reader before the statement can commit.
An acknowledged mutation has an affected-row count and an empty stream.
The CLI consumes the statement result through this interface. A statement
failure is reported before any batch can be printed. A later checked
transfer can fail after completed batches have been delivered.
