# Native C++ policy gate

Requirements GFS-CPP-POLICY-001 and GFS-VERIFY-001.

The [C++23 policy](../../development/cpp23-policy.md) applies to each owned
native source. The build, standalone checker and analysis profile enforce
different observable parts of that policy.

## States and guards

`Q = {requested, inventory, checking, accepted, rejected}` with
`Q0 = {requested}`. The checker owns a sorted path list, temporary source
bytes and ordered diagnostics. The checkout and tool configuration are
borrowed and remain stable during an invocation.

- Inventory covers the native formatting roots and extensions, including
  tests, fuzzing and Objective-C++. The upstream SQL fixture subtree and
  retained historical evidence are outside scope. An unsafe path, budget
  violation or failed read rejects the invocation before acceptance.
- The default build checks the lexical policy before any non-bootstrap
  native target can compile, even with tests disabled. Foundation and the
  checker provide the checker executable. They compile with mandatory
  formatting and fatal compiler diagnostics before the lexical gate runs.
  The checked inventory includes their own sources.
- Test departures are limited to the exact paths and token forms used by
  the allocation-failure override and the child-process crash injector.
  Every other lexical rule remains applicable to those files.
- The analysis profile runs the selected analyzer checks as errors for
  every registered target in that configuration. It includes test and
  tool sources, headers reached by the build, opted-in experiments and
  fuzz harness objects. Static diagnostics leave authored sources intact.

An accepted source scan emits a success status only after all admitted
paths have been checked. The CMake stamp is published after that status.
Source edits, path additions or removals, and checker changes invalidate
the stamp with the build tool's dependency rules. A standalone scan
inspects the current inventory directly. Diagnostics retain path and line
order across supported participant counts.

## Refinement and verification

Check source discovery and the CMake dependency list against the formatter's
owned scope. Exercise positive and negative examples of the two test
departures and reject the same forms on unrelated paths. Build the ordinary
and test-disabled explicit targets and check that the policy stamp follows
a successful scan. Build the registered targets through `analyze` so tool
and analyzer diagnostics fail the same profile.

Discovery visits each directory entry in scope. Sorting performs
`O(F log F)` path comparisons for `F` admitted files. Tokenization reads
each byte, and the public API check adds a map operation for each recognized
declaration. Sorting `D` retained diagnostics adds `O(D log D)` comparisons.
The costs of path, token and diagnostic comparisons depend on their byte
lengths. A failed parallel batch can be inspected once more on the caller.
Retained scan state includes the sorted paths, accumulated diagnostics and
at most one input file and its tokens per participant. The scan limits
each source to 8 MiB, the inventory to 10,000 files, and participants to four.
Lexical checks establish spelled forms. Types, ownership, failure paths,
and lifetime protocols also require compiler, analyzer, test and
design-review evidence.
