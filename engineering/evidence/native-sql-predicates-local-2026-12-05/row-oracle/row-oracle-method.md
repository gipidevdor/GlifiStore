# Native row predicate equivalence oracle

The same public SQL query evaluates each row predicate beside a scalar rewrite.
Each pair must have equal values, including UNKNOWN. The probe verifies result
encounter order as well as equality, ordering, membership, NULL tests,
null-safe equality and ranges on 4,096 nullable rows. It verifies both the
delta input and the consolidated column input. The probe is a correctness
control with no timing interval.

From the GlifiStore source root, link the probe against the native Release
archives built from the measured source. Set `BUILD`, `PROBE` and `OUTPUT`
to the build directory, this directory and the intended temporary executable.

```sh
xcrun clang++ -O3 -DNDEBUG -std=c++23 -I include "$PROBE/row-oracle.cpp" \
    "$BUILD/libglifistore_engine.a" "$BUILD/libglifistore_grammar.a" \
    "$BUILD/libglifistore_storage.a" "$BUILD/libglifistore_foundation.a" \
    -framework CoreFoundation -o "$OUTPUT"
"$OUTPUT"
```

[Exact result](row-oracle-output.log) · [Executable digest](row-oracle-executable.sha256)
