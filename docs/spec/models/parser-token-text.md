# Parser token text comparison and ownership

- Status: implemented after prior model review
- Requirements: GFS-SQL-001, GFS-OPT-001, GFS-MODEL-001
- Authority: [frontend tooling](frontend-tooling.md)
- Source and regression: `src/parser/parser.cpp`, `tests/sql_tests.cpp`

The parser borrows the current token and spelling for a synchronous comparison.
For `matches`, it enters `Received` with an ASCII spelling already in the
same lowercase form as existing keyword and symbol probes. A quoted identifier
or a different extent returns `Different` without allocating. Equal extents
enter `Comparing`. For each byte, fold only ASCII `A` through `Z`, XOR against
the corresponding expected byte and accumulate the result with bitwise OR.
After all bytes, a zero accumulator returns `Equal`. The cursor changes only
if the existing `take` operation observes equality. A caller that needs a
stored unquoted identifier still materializes the folded string with the same
byte mapping.

Quoted tokens received from the lexer include both delimiters. The lexer has
already established that every matching interior delimiter is doubled. The
parser enters `Quoted`, borrows the exact interior and searches for the same
delimiter byte. Absence transitions to `Owned` by copying the entire interior
once. Presence transitions through `Unescaping`, copying bytes in source order
and consuming each doubled delimiter as one. Only the resulting owned string
can survive the parser. The existing identifier and literal consumers retain
their checks, offsets and error handling.

In `Comparing`, the accumulator is zero exactly when every byte of the
examined prefix matches after ASCII folding. In `Unescaping`, the output
matches the decoded prefix. All cursors are within their borrowed extents.
Whitespace, locale, quoted identifier case, UTF-8 bytes, embedded NULs and SQL
diagnostics retain the lexer and parser contracts. Comparison allocates no
storage. Construction of owned token text still uses standard string storage.

The loops are bounded by token extent and use no locks, retries or retained
borrows. Verify mixed-case keywords and unquoted identifiers, mixed-case quoted
identifiers, escaped and unescaped strings, numeric and punctuation probes,
bad tokens, selected diagnostics and text ownership. Compare native Release
complete parses with the former per-probe string construction and character
append loops, including escape-heavy input. Inspect the code generated for the
byte comparison before making a branchless machine-code claim.

## Pratt infix token classification [I]

At `infix`, the parser borrows the lexer token at its current cursor. Symbols
can denote comparison or arithmetic operators. Unquoted identifier tokens can
denote `OR`, `AND` or `IS` under the ASCII keyword comparison. Other tokens
and nonoperators yield zero binding power and retain the cursor for the caller.
Known operators return their spelling and unchanged binding power. Keyword
spellings use the canonical lowercase literals, while recognized symbols use
their exact spelling.

Classifying a token does not change it, allocate, or examine a long spelling
after a fixed-length check rejects it. A known operator whose power meets the
current minimum advances the cursor, copies its name into the owning AST and
continues the established Pratt transition. `IS NOT NULL` retains its dedicated
node spelling and right-hand literal. Recursion, node limits and parameter
numbering stay in their existing phases. If the enclosing construct rejects a
nonoperator token, its diagnostic still refers to the same token offset.

Identifier admission matches the token kind before folding an unquoted name.
Mixed-case and quoted names retain their established owning representations.
Validate the recognized operators and mixed-case precedence against the exact
AST. Use a deep expression with a long following nonoperator to exercise
rejection after repeated infix checks. Compare complete native parses of valid
and rejected statements against the owning-token classifier before promoting
the refinement.

## Small frontend reservations [I]

Both lexer modes begin with an empty owning token vector. After skipping
leading trivia and reading the first unquoted word, a suffix of 16 through
128 bytes admits a one-time reservation for 16 tokens, including the end
sentinel. A word-first statement within this range can reuse this capacity
across subsequent emissions. Empty or trivia-only input still grows only at
the end sentinel. A suffix outside the range uses ordinary vector growth.
The reservation has a constant bound and gives no admission to additional
tokens. The existing byte and token limits, token spans, offsets, trivia
handling and error precedence continue to govern scanning.

A Pratt binary node first admits the height of both completed children.
Once the height check succeeds, reserve both child slots before transferring
either owning pointer into the node. Moving the children retains the exact
AST and order. The extra reservation cannot outlive the owning AST. Neither
transition changes borrow lifetimes or adds hidden parser modes. Allocation
failure follows the existing frontend allocation boundary. Verify both
lexer modes and compare complete short and long statement costs through the
same native parser and SQL entry points.

## Guarded lexer punctuation dispatch [I]

After whitespace handling, the lexer examines the current byte and remaining
extent before choosing how to handle punctuation. A dash followed by a dash
enters the existing line comment scanner. A slash followed by a star enters
the existing block comment scanner. The next-byte read is guarded by the
remaining extent and occurs only for a possible comment opener. The comment
scanners retain cursor progress, diagnostic offsets and handling at the end of
input.

After comment, word, quote and number handling, a possible comparison
operator admits a two-byte symbol only if both bytes form an existing pair
and the second byte is in range. Otherwise the existing one-byte punctuation
alphabet either emits one symbol or rejects the current byte with the existing
syntax result. The opening dot of a leading-fraction number remains a number
transition. A standalone exclamation mark remains invalid.

The dispatch borrows the same input bytes, retains the checked bounds and
allocates no additional storage. Verify exact token kind, text and offset for
each accepted input. Compare code, text and offset for each error against the
previous lexer, including byte and token limits and inputs ending at every
punctuation boundary. Use native matched full parses and tokenization before
changing the default.

The matched tokenizer witness compares both modes with the pinned previous
lexer. It covers every pair of input bytes both alone and after the same
nontrivia prefix, deterministic punctuation-heavy cases, and the token and
input byte limits. Each checked stream retains its token capacity and exact
borrowed slice. Native Release and AddressSanitizer/UndefinedBehaviorSanitizer
runs passed. The native SQL lexer, Pratt AST and generated grammar suite
passed with the same candidate. The process-paired frontend probe times
complete tokenization and parsing on short point updates, comparison
predicates, trivia and bounded INSERT batches.

## Scalar literals and INSERT row capacity [I]

In the prefix state, tokens classified as numbers or quoted strings by the
lexer select their existing literal transitions immediately. The separate
prefix dispatch refinement covers the remaining token kinds. A number starts a signed
integer conversion without consuming its token. Reaching the end of the token
selects BIGINT and retains the checked overflow outcome. Otherwise the lexer
invariant supplies a decimal point or exponent marker at the first unconsumed
byte. The existing approximate conversion validates the complete token and the
finite result. A leading decimal point takes the same approximate transition
when the integer conversion consumes no bytes. AST node admission precedes
conversion and the lexer token remains current until success. Unary signs,
row-count contexts, token limits, syntax and error offsets retain their guards.

The INSERT parser owns each row until its closing delimiter succeeds. After
the first expression succeeds, a subsequent row may reserve at most sixteen
slots using the preceding admitted row width. This leaves enough capacity for
the common repeated-width shape. Each reservation derives from an already
parsed row and the total reserved slots are bounded by the admitted expression
count. Reserving does not consume any additional token or validate a row's
width. The existing append and closing delimiter transitions retain the
original order and diagnostics. Allocation failures follow the frontend's
existing resource boundary.

The grammar generator emits unique keywords from an ordered set using the
same lexicographical order as the borrowed string-view comparison. The
reserved-keyword query uses that ordering to narrow the search and returns
the same exact membership answer. Contextual identifier admission retains the
existing post-query exception list. Generated rule metadata, grammar provenance,
and deterministic generation retain their authorities.

Validate byte-exact integers, exponent forms, leading fractional points,
overflow and malformed token diagnostics. Compare owning ASTs and errors
through the same native parse entry point. Exercise repeated and varying row
widths, heterogeneous value kinds, mixed case and contextual identifiers.
The matched native Release witnesses compare exact numeric results and
diagnostics with the prior parser. They time complete parses on numeric,
quoted, identifier-heavy, short, bulk and temporal workloads.

## Prefix dispatch by token kind [I]

The prefix state first classifies the existing token by its lexer kind.
Quoted identifiers go through the existing unquote and identifier check.
Unquoted words dispatch on their first ASCII-folded byte before doing full
keyword checks. Unmatched words use the existing identifier-admission
transition. Contextual words still require their existing lookahead, and
COUNT and SUM still require the aggregate syntax once their word matches.

Symbol prefixes classify the established single-byte prefixes only. An
opening parenthesis parses and closes its nested expression, a parameter
advances the existing ordinal, and unary plus or minus uses the existing
precedence. Minus followed by the exact minimum BIGINT magnitude retains
its direct literal transition. Every other symbol and the end sentinel
reject at the cursor with the prior syntax diagnostic.

Both dispatches borrow the same lexer tokens and introduce no mutable
classification state. The fully scanned sequence includes an end sentinel.
Identifier tokens are nonempty. Cursor advances, checked node admission and
height checking keep their existing ordering. The AST retains owning strings.
Every skipped comparison fails by token kind, symbol width or first
ASCII-folded byte.
Verify AST shape, parameter order and the full diagnostic triple against
the previous parser, including contextual words, malformed aggregates and
prefixes at recursion and node limits. Compare native complete parses on
column, parameter, temporal and quoted controls.

## Copying the prefix of an escaped token [I]

Once the lexer admits a quoted token, the first interior delimiter splits
the borrowed body into a leading run and the remaining escaped text. Each
byte of the leading run maps to exactly one output byte unchanged. The
parser can copy that run into the existing exactly sized owning string
before applying its paired-delimiter decoding loop from the first interior
delimiter. The original source scan and output extent calculation remain
the guards for that copy. A zero-length run requires no bulk copy.

The output allocation and caller-owned input do not overlap. The copy
writes only before the decoded suffix, within the allocation's exact
logical extent. The suffix retains its cursor progression and output
bytes. Token admission, source offsets and diagnostic order do not change.
Check both quote characters, an escape at the first interior byte,
an escape after a long prefix, embedded NUL and absent escapes. Compare
native complete-parse measurements on sparse and dense escape patterns
and ordinary token controls before enabling this refinement. The native
witness covers a 32,768-byte prefix before a final escape and checks that
both literal and identifier ASTs preserve embedded bytes after parsing.

## Proving a plain identifier unreserved [I]

The identifier-admission transition has already received a nonempty plain word
from the lexer and produced its owning ASCII-folded name. A constant table
records the represented lengths of reserved words for each first ASCII byte.
The table derives its 128 masks of 32 bits from the authoritative generated
set during compilation.
If the length fits the table and the corresponding bit is absent, exact
membership is impossible. Otherwise use the existing reserved-word search and
contextual exceptions. An out-of-range length always uses the existing search.

The filter reads the admitted first byte and checks the length before any shift.
It preserves the owned spelling, input cursor, contextual treatment and each
diagnostic. Quoted identifiers retain their original admission path. The table
has fixed immutable storage and does not change statement allocation.
Refinement checks all generated reserved words and contextual exceptions, mixed
case, underscores and long names against the previous parser. Native paired
measurements compare complete parses on name-heavy and short mixed cases and
keep positional, literal and quoted controls.

## Bulk copying sparse escaped suffixes [I]

The quoted-token transition owns its result and borrows the lexer-validated
body synchronously. As before, a first interior delimiter splits a
delimiter-free prefix from a suffix, and the total delimiter count gives the
exact decoded allocation size. Define the sparse mode by a suffix with at most
one delimiter byte per 64 encoded bytes. The dense mode retains the byte
decoder, as does a short suffix. The existing no-escape transition is unchanged.

After copying the prefix, the sparse decoder starts at the known first
delimiter. Emit one delimiter for the admitted pair and advance past both
encoded bytes. With more counted pairs, search the remaining bounded suffix
for its next delimiter, copy the intervening source run, and return to the
pair state. After the last counted pair, copy the remaining delimiter-free
suffix and complete the owning string.

The consumed source prefix always decodes to the written output prefix, and
its extent minus the number of consumed pairs equals the number of output
bytes. The lexer's pairing invariant admits each two-byte advance, including
an escape at either end of the body. Source runs exclude every delimiter,
range ends stay within the body, and borrowed input never overlaps the
destination. The exact allocation and source prefix arithmetic remain bounded
by the input limit. Resources, publication, exception propagation and checked
diagnostics follow the surrounding quoted-token model.

Verification compares exact AST and diagnostic outcomes on both delimiter
kinds, multiple escape positions, dense and sparse runs, an empty trailing
run and embedded NUL. Native measurements must include a long suffix after
its first escape and paired ordinary, dense, short and late-escape controls.

## Repeated SQL syntax at the execution boundary [I]

The synchronous database and transaction APIs may reuse a complete parser
result with the exact same input bytes. Admission checks database health
first and limits retained input to 1,024 ASCII bytes. The native lexer can
classify non-ASCII whitespace using the current C character locale. A
statement with any high-bit byte uses the ordinary parse in the calling
thread's locale even when an earlier call admitted the same bytes. This
preserves the lexer contract for quoted text, identifiers and comments as
well as for bytes at token boundaries. SQL parsing by the public parser
remains independently owning. A thread keeps at most one cached
entry and an optional fingerprint of the last successfully admitted parse.
It retains no database, bindings, parameters, values read from storage or
snapshot from an earlier execution.

| State and guard | Transition and outcome |
| --- | --- |
| `Admitted` with exact owned text match | Borrow the cached immutable AST through a local shared owner. Check the API's SELECT-only guard, then bind and execute on the current catalog and parameters. |
| `Admitted` with no match or an oversized input | Use the ordinary parser. An error keeps its original diagnostic. Apply the SELECT-only guard before considering retention. |
| `Parsed` with a match of the previous fingerprint and ASCII input | Attempt to retain the owned input and parser result as one cache entry. The promotion check scans at most 1,024 bytes. A fingerprint collision can only affect this retention choice. An exact owned-text hit already inherits the entry's ASCII admission. |
| `Parsed` without promotion or on allocation failure | Pass the same owning AST directly to the execution. Keep execution and binding independent of optional cache allocation. |
| `Executing` including a nested operation on the same thread | Bind as before and use only read access to parser-produced nodes. The current call's local owner keeps its AST live even if the cache entry is replaced. |

Publication and parameter admission are unchanged. Thread-local lookup and
replacement have no shared lock or cross-thread cache state. Owned input and
the parser's input-size-proportional node and token bounds limit retained
memory per thread. Retention does not prolong the lifetime of a catalog or
any borrowed token text. Thread exit releases the cache.

Verify the ordinary and reused paths using equal result rows, typed
parameters, binding through different catalog schemas, edited input addresses,
SELECT-only rejection and the same parser diagnostics. Repeat the same text
under native UTF-8 and C thread locales, including a non-ASCII whitespace byte
and UTF-8 inside quoted text. Compare native
Release repetitive statements and controls with fresh or oversized SQL
and measure repeated narrow reads and full-batch insertion.
[Historical native OLTP results](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-oltp-reads-local-2026-12-02/README.md)
