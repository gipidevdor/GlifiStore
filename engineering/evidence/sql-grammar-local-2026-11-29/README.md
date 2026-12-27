# Official SQL grammar and deterministic tooling — local campaign

Date: 2026-11-29. Scope: pinned ISO grammar provenance, a bounded C++23 structural
auditor and repeatability checks. This evidence does not establish SQL conformance,
parser equivalence, reproducibility of every binary, tool qualification or a release.

## Inputs and environment

- Official ISO SQL/Foundation edition-6 BNF XML, 596114 bytes.
- SHA-256: `e8f69aea3a3a300d710c9be8aaa35e0c14044ba4f4f471b9c3bf35b6a7309ff6`.
- URL, correction-state limits and expected inventory: `grammar/iso/manifest.json`.
- macOS 27.2.1 arm64; Apple clang 21.0.0; CMake 4.5.0; Ninja; C++23.
- `sanitizers` preset: Debug, ASan and UBSan. clang-format 21.1.8.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
cmake --preset sanitizers -G Ninja
cmake --build --preset sanitizers
build/glifistore_assurance . --write-generated
GLIFISTORE_TEST_DIRECTORY="$HOME/Library/Caches/glifistore-tests" \
  ctest --preset sanitizers --parallel 3
```

## Results

All 15 CTest suites passed in 2.55 seconds with no ASan/UBSan report. Formatting
passed on 37 native files. Existing runtime integration suites remained passing.

The official source inventory contains 1758 unique definitions, 4427 internal
references, no missing or external references, and 38 `seeTheRules` markers.
`audit.json` preserves the owners of those markers and explicitly states that
parser generation is not ready. Its `vocabulary_baseline` labels the accepted
reader vocabulary, not the authenticity of arbitrary input; the separate manifest
fingerprint supplies provenance for this particular artifact.

The C++23 reader self-tests include malformed XML/UTF-8, duplicate attributes and
definitions, unknown constructs, entity/XXE rejection, input/node/depth limits,
reference classification and deterministic sorted reports. It is a deliberately
limited ISO-vocabulary reader; internal DTD declarations are inert and do not
provide general XML DTD validation.

Two independent audit processes produce byte-identical JSON. The prototype EBNF
compiler also produces byte-identical generated C++ headers from identical grammar
bytes placed in different input/output directories. These tests hold the generator
binary and toolchain fixed; they do not prove identity across arbitrary toolchains.

A separate negative experiment copied the manifest and official XML to a bounded
scratch tree, changed one byte without changing length and invoked the CMake
provenance gate. Configuration correctly rejected it. The expected rejection is
retained in `provenance-negative.log`; the temporary fixture was removed.

## Remaining obligations

Application of the 2026 corrigendum to the downloaded XML is not verified. The
38 textual-rule markers require review against the full normative text. The
runtime parser still implements the existing local subset; no full ISO XML-to-IR,
parser/AST generation or semantic equivalence is established by this campaign.

SQL:2023 Core coverage, SQLSTATE, strict-mode behavior, controlled runtime I/O and
scheduling replay, independently reviewed SQL result models, bitwise floating-point
policies and fully reproducible macOS binaries remain planned. All conformance,
complete-product and release gates remain open. Absolute zero-defect guarantees
are not inferred from deterministic output or passing tests.

`SOURCE_SHA256SUMS` fingerprints the changed implementation/configuration and
provenance inputs. `SHA256SUMS` fingerprints this record and retained output bytes.
`artifacts.json` records observed input, binary and generated-output fingerprints
from this one campaign; it does not turn a recorded binary hash into a reproducible-build claim.
Build trees, redundant downloads and scratch data were removed after verification.
