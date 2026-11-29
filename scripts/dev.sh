#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
command=${1:-test}
case "$command" in
    format) cmake -DMODE=write -P scripts/format.cmake ;;
    format-check) cmake -DMODE=check -P scripts/format.cmake ;;
    configure) cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug ;;
    build) cmake --build build --parallel ;;
    test) ctest --test-dir build --output-on-failure ;;
    assurance) build/glifistore_assurance "$root" ;;
    *) echo "usage: $0 {configure|build|test|format|format-check|assurance}" >&2; exit 2 ;;
esac
