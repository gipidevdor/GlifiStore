# Focused pager verification

A strict `-O2` AppleClang build exercised the native pager and buffer suite.
The checked-superblock test bounds the largest heap request below the bitmap
extent and checks geometry rejection, ownership exhaustion and clean retry.
The page fault matrix crosses owned and borrowed reads with malformed or
truncated headers and payloads. Each case checks the first error, the poisoned
successor and the exact caller bytes under diagnostic allocation exhaustion.
The suite also checks the fixed wire bytes and checksum against the portable
codec, superblock selection, and buffer-pool replacement.

To reproduce, build the test and five implementation units from the source
root. Set `OUT` to a new scratch directory and `PRIOR` to the authenticated
preceding source root.

```sh
compile() {
    xcrun clang++ -std=c++23 -O2 -Iinclude -Isrc -Itests -pthread \
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow \
        -Wimplicit-fallthrough -Werror -c "$1" -o "$2"
}
mkdir -p "$OUT/current-db" "$OUT/prior-db" "$OUT/prior"
compile tests/page_tests.cpp "$OUT/tests.o"
for source in src/storage/pager/page_file.cpp src/storage/buffer/buffer_pool.cpp \
    src/storage/index/leaf_page.cpp src/platform/snapshot_checksum.cpp \
    src/platform/crc32c_shift.cpp; do
    compile "$source" "$OUT/$(basename "$source" .cpp).o"
done
xcrun clang++ -pthread "$OUT/"*.o -o "$OUT/current"
GLIFISTORE_TEST_DIRECTORY="$OUT/current-db" "$OUT/current"
```

The native negative runs substitute the preceding `page_file.cpp` object
while retaining the current native backend and test executable inputs. This
isolates the pager contract from the independently refined native error
boundary. Run once with the suite's normal order and once with the
`malformed_page_diagnostic_failure(scratch)` call moved immediately before
`pager_reopen_allocates_only_admitted_map(scratch)` to expose both regressions.

```sh
compile "$PRIOR/src/storage/pager/page_file.cpp" "$OUT/prior/page_file.o"
for name in tests page_diagnostics_first; do
    test "$name" = tests || compile "$OUT/prior/page_diagnostics_first.cpp" "$OUT/$name.o"
    xcrun clang++ -pthread "$OUT/$name.o" "$OUT/prior/page_file.o" \
        "$OUT/buffer_pool.o" "$OUT/leaf_page.o" "$OUT/snapshot_checksum.o" \
        "$OUT/crc32c_shift.o" -o "$OUT/prior/$name"
    GLIFISTORE_TEST_DIRECTORY="$OUT/prior-db" "$OUT/prior/$name"
done
```

The first prior run rejects the geometry-order assertion. The second rejects
the corruption-code assertion. The candidate passes both plus the rest of the
pager and buffer tests. The selected storage translation unit passes the
adopted `clang-tidy` configuration.
