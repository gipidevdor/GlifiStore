#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
cd /Users/gpicchiarelli/Documents/GlifiStore
iteration=/private/var/tmp/glifistore-next-arch.uDrzs7
build="$iteration/prior-build"
export CLANG_FORMAT="$PWD/.tools/venv/bin/clang-format"
args=(-DGLIFISTORE_SQLITE_REFERENCE=ON -DGLIFISTORE_SQLITE_COMPARISON=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DSQLite3_INCLUDE_DIR:PATH=/opt/homebrew/opt/sqlite/include -DSQLite3_LIBRARY:FILEPATH=/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib)
case "$1" in
 build)
    gzip -c "$build/compile_commands.json" > "$iteration/coverage-prior-compile-commands.json.gz"
    shasum -a 256 "$build"/libglifistore_{engine,storage,grammar,foundation}.a > "$iteration/coverage-prior-archive-hashes.log"
    cmake --fresh --preset coverage -G Ninja -B "$build" "${args[@]}" > "$iteration/checked-coverage-configure.log" 2>&1
    cmake --build "$build" --parallel 2 --target all glifistore_reference_scale > "$iteration/checked-coverage-build.log" 2>&1
    ;;
 collect)
    cmake --build "$build" --parallel 2 --target all glifistore_reference_scale > "$iteration/checked-coverage-final-build.log" 2>&1
    cmake -DBUILD_DIR="$build" -P scripts/coverage.cmake > "$iteration/checked-coverage-report.log" 2>&1
    cp "$build/verification/coverage/environment.log" "$iteration/checked-coverage-environment.log"
    cp "$build/verification/coverage/tests.log" "$iteration/checked-coverage-tests.log"
    cp "$build/verification/coverage/summary.json" "$iteration/checked-coverage-index.json"
    cp "$build/verification/coverage/summary.txt" "$iteration/checked-coverage-index.txt"
    python3 -B "$iteration/checked-coverage-review.py" > "$iteration/checked-coverage-review.log" 2>&1
    python3 -B - <<'PY'
from pathlib import Path
import tarfile
root=Path('/private/var/tmp/glifistore-next-arch.uDrzs7')
base=root/'prior-build/verification/coverage'
profiles=list((base/'raw').rglob('*.profraw'))
(root/'checked-coverage-profile-counts.txt').write_text(f'{len(profiles)} profiles\n{sum(p.stat().st_size for p in profiles)} raw bytes\n')
with tarfile.open(root/'checked-coverage-reports.tar.gz','w:gz') as archive:
    for name in ('environment.log','tests.json','tests.log','summary.json','summary.txt'):
        file=base/name; archive.add(file,arcname=name,recursive=False)
    for report in sorted((base/'reports').iterdir()):
        for name in ('summary.json','summary.txt','report.log','merge.log','export.log','profile-inputs.txt'):
            file=report/name
            archive.add(file,arcname=file.relative_to(base).as_posix(),recursive=False)
PY
    ;;
 fuzz-build)
    cmake --fresh --preset fuzz -G Ninja -B "$build" -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++ "${args[@]}" > "$iteration/checked-fuzz-configure.log" 2>&1
    /opt/homebrew/opt/llvm/bin/clang++ --version > "$iteration/checked-fuzz-toolchain.log"
    cmake --build "$build" --parallel 2 --target glifistore_fuzz_checks > "$iteration/checked-fuzz-build.log" 2>&1
    ;;
 *) exit 1;;
esac
