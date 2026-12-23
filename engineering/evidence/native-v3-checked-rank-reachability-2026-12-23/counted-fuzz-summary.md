# Bounded counted-directory codec fuzzing

The standalone LLVM sanitizer harness completed 6,142 runs, with libFuzzer's reported active time of 21 seconds (process wall time 21.320 s). Exit code 0; no failure artifacts. The harness composes two admitted compact leaves with gaps and tombstones, compares their separately encoded bytes and counted branch against independent little-endian decoding, verifies exact live ranks, and mutates count, owner, mode, height, child references, row location and extent with CRC resealing. It checks maximum fanout and first excess, zero-count subtrees, locally admissible balanced false count claims against reached child validation, and rank output reset. General SQL and file/WAL recovery have their separate verified profiles; this harness establishes bounded counted-directory codec and reached rank-path evidence only.

[Invocation](counted-fuzz-invocation.json) · [Seed identities](counted-fuzz-seeds.json) · [Native fuzzer log](counted-fuzz.log).
