# Explicit partial owner extraction after the measured source

The integrated clang-tidy profile rejected the two consecutive rvalue-qualified
extractions from `CatalogWriter` under `bugprone-use-after-move`. The first
extractor transfers only the vector of directory rank candidates; the second
transfers the private image owner. The implementation now exposes that first
partial transfer through an lvalue-qualified method, so the subsequent final
image extraction remains explicit. The [exact two-line source patch](rank-lvalue-extraction.patch)
changes only the reference qualifier and the call expression.

- Measured source SHA-256 `40896b824c266c8b6cee6ccf0c5a11a42844edb92f2134763f030c668aa21365`.
- Final source SHA-256 `ac559bed777e1583a493a779573e9a2af29b53abf122ec397bf45cf2a086dcc2`.
- Identical complete native Release Mach-O object SHA-256 `045c8751c2d77187bc63f35cfbb65be9b83662090629892dc65e59aa660ab588`.

Before the edit, the exact measured writer source was saved privately and
matched the measured candidate source manifest. Both compilations ran the
retained candidate Release compile command for `paged_catalog_writer.cpp`
with identical compiler, source path, working directory, flags and includes.
Only the `-o` destination pointed into private scratch. The
[measured compilation](measure-writer-compile.log), [final compilation](final-writer-compile.log)
and [complete object equality](rank-lvalue-object-equivalence.log) retain the
actual commands, hashes and a successful `cmp`. The complete object bytes
match, including all emitted machine code, constants, symbols and relocation
records. The earlier measurement identity and the final verification identity
remain explicitly distinct, with the exact object equivalence supporting
use of the measured observations for this clarification.
