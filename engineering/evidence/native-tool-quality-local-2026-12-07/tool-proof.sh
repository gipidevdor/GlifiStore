#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
scratch=$1
source="$scratch/candidate-source"
mkdir -p "$scratch/tool-proofs/grammar" "$scratch/tool-proofs/assurance"
base=$(cat "$scratch/base")
git show "${base}:tools/grammar_compiler/main.cpp" > "$scratch/preceding-grammar.cpp"
/usr/bin/clang++ -std=c++23 -O2 "$scratch/preceding-grammar.cpp" -o "$scratch/preceding-grammar"
/usr/bin/clang++ -std=c++23 -O2 "$source/tools/grammar_compiler/main.cpp" -o "$scratch/grammar_compiler"
printf 'existing generated header\n' > "$scratch/original-header"
for stage in grammar_compiler assurance; do
  /usr/bin/clang++ -std=c++23 -O0 -g -fprofile-instr-generate -fcoverage-mapping "$source/tools/$stage/main.cpp" -o "$scratch/$stage-coverage"
done
fixture="$scratch/tool-proofs/grammar"
export LLVM_PROFILE_FILE="$fixture/%m-%p.profraw"
"$scratch/preceding-grammar" "$source/grammar/sql.ebnf" "$fixture/prior.hpp"
"$scratch/grammar_compiler-coverage" "$source/grammar/sql.ebnf" "$fixture/candidate.hpp"
cmp "$fixture/prior.hpp" "$fixture/candidate.hpp"
{
  printf 'Actual prior source %s\n' "$base"
  printf 'Candidate source %s\n' "$(head -1 "$scratch/identity")"
  wc -c "$fixture/candidate.hpp"
  shasum -a 256 "$fixture/prior.hpp" "$fixture/candidate.hpp"
} > "$scratch/tool-proof.log"
GLIFISTORE_TEST_DIRECTORY="$fixture" cmake -DCOMPILER="$scratch/grammar_compiler-coverage" -DINPUT="$source/grammar/sql.ebnf" -DBUILD_DIRECTORY="$fixture" -P "$source/cmake/CheckGrammarGeneration.cmake" >> "$scratch/tool-proof.log" 2>&1
# The file-size limit applies to output while profiling stays in the parent.
for tool in preceding-grammar grammar_compiler; do
  target="$fixture/$tool-limited.hpp"
  cp "$scratch/original-header" "$target"
  result=0
  /bin/sh -c 'trap "" XFSZ; ulimit -f 1 || exit 125; exec "$1" "$2" "$3"' limited-write "$scratch/$tool" "$source/grammar/sql.ebnf" "$target" >> "$scratch/tool-proof.log" 2>&1 || result=$?
  [[ "$result" == 1 ]]
  if [[ "$tool" == preceding-grammar ]]; then
    prior_size=$(stat -f %z "$target")
    complete_size=$(stat -f %z "$fixture/prior.hpp")
    [[ "$prior_size" -gt 26 && "$prior_size" -lt "$complete_size" ]]
  else
    cmp "$scratch/original-header" "$target"
  fi
  printf '%s status %s output bytes %s\n' "$tool" "$result" "$(wc -c < "$target" | tr -d ' ')" >> "$scratch/tool-proof.log"
done
[[ -z $(find "$fixture" -name '.glifistore-staging-*' -print) ]]
export LLVM_PROFILE_FILE="$scratch/tool-proofs/assurance/%m-%p.profraw"
"$scratch/assurance-coverage" --self-test >> "$scratch/tool-proof.log" 2>&1
for pair in 'grammar_compiler grammar' 'assurance assurance'; do
  tool=${pair%% *}
  records=${pair##* }
  coverage="$scratch/tool-proofs/$records"
  xcrun llvm-profdata merge -sparse "$coverage"/*.profraw -o "$coverage/run.profdata"
  xcrun llvm-cov show "$scratch/$tool-coverage" -instr-profile="$coverage/run.profdata" "$source/tools/staged_output.hpp" -show-branches=count > "$scratch/coverage-$records.log"
done
