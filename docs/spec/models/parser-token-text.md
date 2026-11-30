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
