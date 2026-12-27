# SQL quoted-token scanning

- Status: implemented after prior model review
- Requirements: GFS-MACOS-KERNELS-001, GFS-PLATFORM-001, GFS-MODEL-001, GFS-SQLSTANDARD-001
- Authorities: [platform boundary](platform-boundary.md), [frontend tooling](frontend-tooling.md)
- Sources: `src/lexer/lexer.cpp`, `src/lexer/sql_quote_scan.hpp`, `src/platform/sql_quote_scan.cpp`
- Native test: `tests/sql_tests.cpp`

## States and modes

The lexer owns its cursor and token vector. The scanner borrows a readable
suffix of the original immutable input for one synchronous call. The supplied
delimiter is one ASCII quote byte. The call starts at `Searching` with no
bytes ruled out. It ends at `Found`, with the offset of the first equal byte,
or `Exhausted`, with the input size. The lexer alone interprets doubled
delimiters, emits tokens and maps exhaustion to the existing syntax error.

The portable reference searches a byte at a time. The selected mode admits
the NEON implementation only when compiling a macOS arm64 target with NEON
and little-endian byte order. The selected mode uses the reference on other
targets. The lexer searches suffixes shorter than 20 bytes in its ordinary
byte loop. On a longer suffix it checks the first four bytes before calling
the platform scanner, which then has at least 16 readable bytes. Modes do
not change during a search. The reference is privately accessible for matched
verification and measurement.

## Guarded transitions

| From and guard | Action and successor |
| --- | --- |
| `Searching`, native mode and at least 64 readable bytes remain | A bulk test compares four complete blocks together. Advance by 64 if no lane matches. Otherwise keep the original offset and narrow the search within that group. |
| `Searching`, native mode and at least 16 readable bytes remain | Compare a whole block. If any lane matches, return the offset of its first match in `Found`. Otherwise advance the ruled-out prefix by 16 and stay `Searching`. |
| `Searching`, reference mode or fewer than 16 readable bytes remain | Compare a remaining byte, if any. An equal byte returns `Found`. Advance by one for an unequal byte, or return `Exhausted` at the end. |
| Lexer receives `Found` | Advance past the quote. If the following byte equals the delimiter, advance past that byte and search again. Otherwise close the token at the same cursor. |
| Lexer receives `Exhausted` | Return the existing unterminated-token syntax error at the opening quote's byte offset. |

## Invariants and refinement

- Every byte before the current offset has been examined and differs from
  the delimiter. The offset stays within the original suffix. A native load
  may be unaligned and only reads bytes of a complete readable block.
- The native mask represents the byte-comparison lanes in little-endian
  order. A nonzero mask yields the first equal lane. The scalar remainder
  preserves the first-match rule, including when the match is at the start
  of the first block, straddles an escaped pair, or is the last input byte.
- ASCII and non-ASCII input bytes occupy their original byte positions.
  Only exact byte equality with the requested quote can terminate a scan.
  Accepted token kinds, source views, offsets, limits and syntax errors are
  determined by the existing lexer transitions.
- Search returns no view or owner and does not touch mutable shared state.
  Its only outputs are the bounded offset and the exhaustion sentinel. The
  caller must preserve the borrowed input throughout the call.

## Progress and verification

Each loop advances or returns. Work is bounded by the suffix length, with no
allocation, I/O, locking, retries or cancellation within the scanner. Token
allocation and SQL length limits retain their existing lexer contract.

Compare the selected and scalar offsets with an independent first-byte
oracle across all lanes, short tails, misaligned inputs, allocation boundaries
and absent delimiters. Test both token types, escaped pairs across vector
boundaries, repeated quotes, non-ASCII bytes and unmatched quotes through
the public tokenizer. Inspect and measure the compiled path on the tested
native target. These checks provide bounded evidence for the stated
refinement obligation.
