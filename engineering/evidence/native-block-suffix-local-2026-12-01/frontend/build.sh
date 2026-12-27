#!/bin/bash
set -euo pipefail
scratch=$1
product=$2
bench=$3
shift 3
xcrun clang++ -std=c++23 -Iinclude -Isrc -I"$scratch/generated" \
    -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
    "$bench" "$product" src/lexer/lexer.cpp src/types/scalars.cpp src/platform/sql_quote_scan.cpp \
    src/platform/sql_space_scan.cpp "$@"
