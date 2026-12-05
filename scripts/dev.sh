#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
command=${1:-test}
case "$command" in
    format) cmake -DMODE=write -P scripts/format.cmake ;;
    format-check) cmake -DMODE=check -P scripts/format.cmake ;;
    configure) cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug ;;
    build) cmake --build build --parallel 3 ;;
    test) ctest --test-dir build --output-on-failure --no-tests=error ;;
    assurance) build/glifistore_assurance "$root" ;;
    check|verify|races|analyze|coverage|fuzz) cmake -DPROFILE="$command" -P scripts/verify.cmake ;;
    *) echo "usage: $0 {configure|build|test|format|format-check|assurance|check|verify|races|analyze|coverage|fuzz}" >&2; exit 2 ;;
esac
