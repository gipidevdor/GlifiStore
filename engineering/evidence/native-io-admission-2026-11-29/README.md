# Native I/O admission: bounded local verification

The prior [model](../../../docs/spec/models/native-io-admission.md) and
[ADR 0015](../../../docs/adr/0015-native-io-admission.md) were written and reviewed
before implementation. A second review required original-request admission
before fault-observer dispatch; that refinement was documented and reviewed
before its code change.
The final read-only peer review confirmed that original state/range checks
precede observer dispatch and found no further material issue in this scope.

[Historical model and ADR hashes](HISTORICAL_MODELS_SHA256SUMS) identify the
working-tree documents used during this verification. The linked documents
have since evolved. Their original bytes could not be verified in the local
Git history. The current evidence manifest covers the retained files and the
historical hash record.

This is a working-tree, standalone verification on macOS 27.2.1, arm64, Apple
Clang 21.0.0. [SOURCE_SHA256SUMS](SOURCE_SHA256SUMS) identifies the source inputs;
it is not a committed-tree identity or a claim about later integrated changes.
The native Windows implementation received source review only.

Three separately compiled executables passed with C++23, fatal warnings, ASan
and UBSan. Ordinary and instrumented native definitions were never linked into
the same executable:

- Ordinary `tests/vfs_tests.cpp`: closed operations, empty/NUL path rejection,
  original handle/lock preservation after rejected reopen, extreme offset and
  resize rejection, untouched canaries and file bytes, and existing native
  transfer/resize/lock/sync contracts.
- The same source with `GLIFISTORE_VFS_FAULT_TESTING=1`: closed operations and
  invalid original ranges produce no observer events even with a failure or
  zero-prefix injection armed. Successful writes after rejected reopen retain
  the original observer path and before/after ordering.
- `tests/macos_sync_tests.cpp`: existing synthetic full-sync/EINTR/directory
  control flow remains valid, including captured numeric native diagnostics.

The [verification log](verification.log) also records scoped C++23 policy
self-tests/repository scan, pinned formatting and `git diff --check`. This is
finite boundary verification, not the full storage recovery/fault matrix.
Transfer splitting at enormous lengths was not exercised with fabricated spans
or huge files. Allocation failure, arbitrary syscall schedules, external path
replacement, Windows native behavior and physical power loss remain open. The
current `Error::message` is still `std::string` and may allocate; numeric native
error formatting alone does not make the error path allocation-free.

Reproduction, from the repository root (replace `/owned/scratch` with an existing
owned directory):

```sh
/usr/bin/clang++ -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow \
  -Wold-style-cast -Werror -Werror=unused-result \
  -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude -Isrc \
  tests/vfs_tests.cpp -o /owned/scratch/vfs
/owned/scratch/vfs
/usr/bin/clang++ -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow \
  -Wold-style-cast -Werror -Werror=unused-result \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  -DGLIFISTORE_VFS_FAULT_TESTING=1 -Iinclude -Isrc \
  tests/vfs_tests.cpp -o /owned/scratch/vfs-instrumented
/owned/scratch/vfs-instrumented
/usr/bin/clang++ -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow \
  -Wold-style-cast -Werror -Werror=unused-result \
  -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude -Isrc \
  tests/macos_sync_tests.cpp -o /owned/scratch/macos-sync
/owned/scratch/macos-sync
scripts/dev.sh format
scripts/dev.sh format-check
git diff --check
```

Generated executables and their owned task cache are removed after retaining
this evidence. No benchmark campaign was added or retained.
