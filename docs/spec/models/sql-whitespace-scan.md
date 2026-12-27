# SQL ASCII whitespace scanning

- Status: implemented after native equivalence checks and paired measurements
- Requirements: GFS-MACOS-KERNELS-001, GFS-PLATFORM-001, GFS-MODEL-001, GFS-SQLSTANDARD-001
- Authorities: [frontend tooling](frontend-tooling.md), [platform boundary](platform-boundary.md)
- Sources: `src/lexer/lexer.cpp`, `src/lexer/sql_space_scan.hpp`, `src/platform/sql_space_scan.cpp`
- Native test: `tests/sql_tests.cpp`

## States and modes

The tokenizer owns its cursor and token collection. Its whitespace
transition recognizes an ASCII space directly. Each other leading byte
retains the `std::isspace(unsigned char)` classification. The tokenizer
advances by that classified byte. If the next byte is an ASCII space
and at least 16 bytes remain, it borrows the suffix for a prefix scan.
The scanner recognizes the six ASCII bytes space, horizontal tab, line
feed, vertical tab, form feed, and carriage return. All six belong to
the whitespace class in every admitted locale. Any remaining byte is
classified by the tokenizer on the next loop. [Darwin C library contract](https://github.com/apple-oss-distributions/Libc/blob/main/locale/FreeBSD/isspace.3)

The scan starts in `Scanning` with offset zero, in either scalar or
native mode. It ends in `Stopped` with the first byte outside the six
or `Exhausted` with the suffix length. The platform selects native mode
at compile time for a little-endian macOS arm64 target with NEON.

## Guarded transitions

| From and guard | Action and successor |
| --- | --- |
| `Scanning`, native and at least 16 bytes remain | Classify every lane by space equality or an unsigned interval from horizontal tab through carriage return. If each lane belongs to the class, advance 16 bytes. Otherwise return the first lane outside the class in `Stopped`. |
| `Scanning`, scalar or fewer than 16 bytes remain | Classify one byte when available. Advance one byte for a class member, return its offset in `Stopped` otherwise, or return the suffix length in `Exhausted`. |
| Tokenizer receives either scan outcome | Advance by the returned prefix length. At the next loop entry, preserve the normal token cap and classification order. At input end, emit the same end token. |

## Invariants and refinement

All passed bytes are members of the six-byte class admitted by the
original whitespace transition. No token can be emitted inside the
passed prefix, so the token cap, checked before the first byte, cannot
be reached while skipping it. The scanner preserves token text, source
slices, byte offsets and the original error order. A non-ASCII byte
terminates the prefix so locale-dependent classification remains in the
tokenizer.

Vector loads touch only whole readable blocks of the immutable suffix.
The narrowed mask holds four bits per lane in order. The number of
trailing one bits divided by four identifies the first incomplete lane.
An exhausted block advances the offset without reading the next block.
The cursor always remains within the input. The scanner returns no
view, retains no state, and uses no allocation, locks or I/O. Each loop
advances or returns, bounding work by input length.

Verify every possible byte and vector position against a scalar class
oracle, plus unaligned and exact-length ends, a final scalar remainder,
and public tokenization with long runs. Check token-cap diagnostics when
whitespace follows the last admitted token. Compare the complete native
tokenizer with the original on compact, indented and padded SQL.
[Paired native comparison](../../../engineering/evidence/native-crc32c-local-2026-11-30/lexer-whitespace-reproduction.txt)
