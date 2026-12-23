# Deferred pair index seed witness

A fault-enabled native Release harness constructs the V3 pair index for two
nonnullable BIGINT members in reverse encounter order with a TEXT payload.
The canonical first deferred-home record creates the table and index, the
second installs a fresh root referencing the same catalog, and the final
installed seed has an empty WAL. Actual recovery checks exact typed cells,
the retained compound declaration and physical index at generations 1 and 2.
Each main/WAL pair is bounded to 384 KiB. Temporary source files are owned by
a local scratch directory and released before input inspection.

The native smoke invokes controls 0, 32, 33 and 51. The three additional
seed files mutate the installed index's type tag, version and degree before
recomputing page checksums. The canonical fixture's physical index page ID
is independently observed as 4, so these changes reach the exact role-8
header offsets. Malformed indexed rows and fences are also exercised by the
focused native codec and catalog reader tests.

- [Smoke driver](pair_fuzz_seed_driver.cpp) · [Build command and result](pair-fuzz-seed-build.log) · [Seed smoke result](pair-fuzz-seed-smoke.log)
- [Physical page witness](pair_fuzz_seed_location.cpp) · [Build command and observed page](pair-fuzz-seed-location.log)
- [Selected clang-tidy result](pair-fuzz-tidy-retry.log)
- [First deferred generation](deferred-first) · [Two deferred generations](deferred-second) · [Installed resealed seed](installed-pair-reseal)
- [Type edit](installed-index-tag) · [Version edit](installed-index-version) · [Degree edit](installed-index-degree)

The smoke exercises canonical seed admission without the sanitizer or
libFuzzer runtime. The separate integrated fuzz campaign supplies those
additional checks.
