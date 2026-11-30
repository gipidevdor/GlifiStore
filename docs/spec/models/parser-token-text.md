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
