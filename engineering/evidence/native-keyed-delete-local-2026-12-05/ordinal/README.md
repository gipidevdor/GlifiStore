# Ordinal transfer after deleting a primary key

Local Release observation on Apple M4, macOS 27.2.1 (26B131), on
2026-12-05. The campaign mirror's compile database selected
`/usr/bin/c++`, Apple Clang 21.0.0 (clang-2100.4.1.1), with the
flags shown below. The timings cover only the two transfer runs over a key
permutation. They exclude SQL binding, rank search, allocation, row ownership
changes, publication and file I/O.

The probe checks both implementations against the scalar oracle across
unsigned extrema, unaligned spans and lengths 0 to 79, including partial
vector tails. It then rotates the kernel order for 21 paired observations
at each size. The lookup probe separately exercises the actual implementation
on 6,439 deletions across ordered BIGINT, indirect BIGINT and indirect TEXT,
verifying every live and deleted key and the unchanged original owner.
The disassembly excerpt covers the product function's two transfer loops.

| Rows | Scalar forced (ns) | C++ ranges (ns) | Explicit NEON (ns) | Paired median NEON latency change |
|---|---:|---:|---:|---:|
| 3 | 3.52 | 4.34 | 5.35 | +22.23% |
| 17 | 9.27 | 7.25 | 8.31 | +14.32% |
| 35 | 12.94 | 5.75 | 7.16 | +16.69% |
| 257 | 74.26 | 24.31 | 28.28 | +16.35% |
| 100,000 | 31,208.4 | 12,846.4 | 12,739.6 | +0.79% |

Use the portable C++ transfer. Apple Clang emits unsigned vector comparison
and addition. Explicit NEON adds latency on the shorter inputs and is within
one percent of the C++ transfer at 100,000 rows. The scalar oracle implements
the same transfer with vectorization disabled.

From the candidate source root, specify the directory that holds these
probe sources as `ordinal_evidence`.

```sh
set -- -O3 -DNDEBUG -std=c++23 -arch arm64 -Wall -Wextra -Wpedantic -Werror \
    -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result
/usr/bin/c++ "$@" "$ordinal_evidence/ordinal_probe.cpp" -o "$ordinal_evidence/ordinal_probe"
/usr/bin/c++ "$@" -Isrc -Iinclude "$ordinal_evidence/lookup_probe.cpp" \
    src/core/memory_primary_key.cpp src/types/scalars.cpp -o "$ordinal_evidence/lookup_probe"
"$ordinal_evidence/lookup_probe"
"$ordinal_evidence/ordinal_probe" > "$ordinal_evidence/paired.csv"
xcrun llvm-objdump --disassemble --demangle "$ordinal_evidence/lookup_probe" \
    | awk '/^[0-9a-f]{16} <glifistore::detail::prepare_primary_key_after_delete/{selected=1; next} /^[0-9a-f]{16} </{selected=0} selected && /cmhi|add[.]4s|ldp.*q|stp.*q/'
```

The measurement applies to the source named in `source.sha256`. Compare
the recorded checksums from the source root before repeating the procedure.
[Archived paired measurements](https://github.com/gipidevdor/GlifiStore/blob/e01957ee387378040ed561adf8fd346290f8fde8/engineering/evidence/native-keyed-delete-local-2026-12-05/ordinal/paired.csv)
