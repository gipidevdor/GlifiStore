# Borrowed SQL operands and catalog extent reuse

This historical campaign compared the published `942170a` engine with borrowed
SQL operands and validated catalog extent reuse on macOS arm64. Its correctness
records and source inventories remain below.
[Environment](environment.log) · [Reference sources](REFERENCE_SOURCE_SHA256SUMS) ·
[Candidate sources](SOURCE_SHA256SUMS)

## Historical benchmark

The two-campaign retention policy removes these older benchmark outputs from the
current tree. The [original report and reproduction method](https://github.com/gipidevdor/GlifiStore/blob/919fb9a/engineering/evidence/expression-catalog-local-2026-11-29/README.md)
and [raw samples](https://github.com/gipidevdor/GlifiStore/blob/919fb9a/engineering/evidence/expression-catalog-local-2026-11-29/native-rss.csv)
remain in Git history. They describe the recorded historical source and host;
they are not current retained performance measurements.

## Correctness checks

The candidate test tree applies the expression and catalog changes to the
published reference. The native Debug suite passed 25 checks with ASan/UBSan.
Five focused checks passed in the separate ThreadSanitizer configuration, and
the installed package passed its standalone C++ consumer test. The witnesses
cover NULL and embedded NUL in TEXT, eager error precedence, owning results,
canonical bytes with different capacity hints, and committing the prior private
catalog after a rejected statement. The pinned formatter passed.
[ASan/UBSan](asan-tests.log) · [ThreadSanitizer](tsan-tests.log) ·
[Installed consumer](install-consumer.log) · [Formatting](format.log)
