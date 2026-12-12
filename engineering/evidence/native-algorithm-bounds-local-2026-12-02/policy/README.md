# C++23 source policy equivalence

The public-header check pairs only recognized expected-return openings.
Its additional matching work is linear in lexical tokens, with one
eight-byte entry per candidate. An automaton preserves the existing
lexical attribute witness and declaration boundaries. The checker retains
its source inventory, byte and participant limits.

The native C++23 Release control uses the same foundation library and
the [campaign control sources](../control-source.patch). The new self-test
compares angle and attribute outcomes against direct scans, including
an unmatched outer opening with a matched inner opening, opaque token
markers, malformed attributes, exact function counts and ordered
diagnostic contents. The same source tree was checked with both tool
binaries. An additional deterministic synthetic suite compared 64
generated public headers with one and four participants.
[Observed results](result.log)

To reproduce the tool build and scoped checks, set `control_tree` and
`candidate_tree` to the two source roots and point `foundation` to the
native Release control library.

```sh
compile_policy() {
    xcrun clang++ -I "$1/include" -std=c++23 -O3 -DNDEBUG \
        -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow \
        -Wold-style-cast -Werror=unused-result \
        "$1/tools/cpp23_policy/main.cpp" "$foundation" -o "$2"
}
compile_policy "$control_tree" "$control_policy"
compile_policy "$candidate_tree" "$candidate_policy"
"$control_policy" --self-test
"$candidate_policy" --self-test
"$control_policy" --jobs 4 "$candidate_tree" > control.log
"$candidate_policy" --jobs 4 "$candidate_tree" > candidate.log
cmp control.log candidate.log
```

[Control checksum](CONTROL_SHA256SUMS) ·
[Candidate checksum](SOURCE_SHA256SUMS)
