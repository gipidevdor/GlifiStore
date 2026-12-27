# Native correctness iteration

GFS-EVID-NATIVE-CORRECTNESS-ITERATION-20261205 records the changes after
`e24157ee1dc2bc0248ad159ab8b5bab23587cb5e` on Apple M4 arm64, macOS 27.2.1
(26B131), SDK 27.2, Apple Clang 21.0.0, CMake 4.5.1 and Ninja 1.13.2.

| Area | Oracle |
| --- | --- |
| Transaction and publication | Exhaust allocation during open, begin, SELECT, append staging, publication-node preparation and a disjoint merge. Check the original committed rows, earlier private writes and publication after retry. |
| Catalog | Sweep allocation cuts through sizing, encoding, indexed encoding and decoding on the caller thread. Require a checked result with no allocation for the exhaustion diagnostic. |
| Durable snapshot | Return `limit` before WAL arm and keep the original snapshot. Sustain exhaustion when a sync fault is reported after WAL synchronization. Require the reopen outcome from storage and SQL guards and verify the exact successor after reopen. |
| SQL | Compare prepared literal or bound escapes with row-sourced escapes across delta and consolidated rows. Check UTF-8, NULL, bounded scan windows, diagnostic order and the exact predicate work boundary. |
| Repository | Require the two SPDX notices before formatting native sources. Exercise absent and malformed notices, inverted ranges, nonregular input rejection, unchanged bytes on failure and explicit native targets with testing disabled. |
| CLI | Show the error category and recovery requirement when the engine cannot supply allocated diagnostic text. Existing integration fixtures cover session behavior, output failure and rollback. |

The new SQL path eliminates repeated preparation within one scan. It reuses
the charged matcher and its scalar, bounded word and eligible native paths.
The revised allocation guards act before publication or preserve the known
commit phase. They add no new data-parallel kernel. Separate opt-in Metal
tests execute filter, order and count oracles. These checks cover the listed
cases on the admitted machine. Physical power loss, exhaustive allocation
cuts, complete schedule coverage and full SQL conformance remain open.

[Release, 80/80](release-tests.log) · [ASan/UBSan, 80/80](sanitizer-tests.log) ·
[ThreadSanitizer, 12/12](races-tests.log) · [Writer fault, 2/2](races-writer-tests.log) ·
[Metal, 4/4](metal-tests.log) · [Installed consumer](installed-consumer.log) ·
[Source digests](SOURCE_SHA256SUMS) · [Tested source patch](source.patch)

## Reproduction

Apply the tested source patch to the baseline revision listed above. It
reconstructs the 27 entries in the source digest manifest.

Use the native Release configuration with both reference-enabled test options.
Build and run CTest over the complete registered suite. Repeat with the Debug
sanitizer configuration and `ASAN_OPTIONS=halt_on_error=1` plus
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. For the race profile, use
Debug with ThreadSanitizer alone, build `glifistore_race_checks` and
`glifistore_concurrent_writer_fault_tests`, then run CTest with
`TSAN_OPTIONS=halt_on_error=1` and `-L '^concurrency$'`. Run the additional
`-R '^concurrent_writer_fault$'` check with the same environment. The Metal
profile enables `GLIFISTORE_EXPERIMENTAL_METAL` in Release, builds the three
Metal test targets and runs CTest with `-L metal`. Set `CLANG_FORMAT` to the
pinned formatter when building in a separate source snapshot.
