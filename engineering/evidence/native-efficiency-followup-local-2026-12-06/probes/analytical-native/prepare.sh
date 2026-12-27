#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

set -eu
probe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
build_root=$(dirname -- "$probe_dir")
source_dir=$build_root/source
historical=$source_dir/engineering/evidence/native-matched-reference-local-2026-12-06/analytical/analytical-scale.cpp
python3 - "$historical" "$probe_dir/analytical-scale.cpp" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
for line in ('#include "reference_scale_sql.hpp"\n', '#include <duckdb.h>\n',
             'using glifistore::bench::Reference;\n'):
    assert source.count(line) == 1
    source = source.replace(line, '', 1)
begin = source.index('class RowReference {')
end = source.index('using Totals =', begin)
source = source[:begin] + source[end:]
begin = source.index('    if (shape.engine == "reference") {', source.index('int main('))
end = source.index('    return 0;', begin)
source = source[:begin] + '''    require(shape.engine == "delta" || shape.engine == "consolidated",
            "expected native analytical mode");
    Native owner;
    benchmark(owner, shape, GLIFISTORE_SQLCMP_REVISION);
''' + source[end:]
Path(sys.argv[2]).write_text(source)
PY
for variant in baseline release; do
    case "$variant" in
      baseline) revision=$(sed -n '3p' "$build_root/identity") ;;
      release) revision=$(sed -n '1p' "$build_root/identity") ;;
    esac
    /usr/bin/clang++ -std=c++23 -O3 -DNDEBUG -arch arm64 -Wall -Wextra -Wpedantic \
        -Werror -Wconversion -Wshadow -Wold-style-cast -Werror=unused-result \
        "-DGLIFISTORE_SQLCMP_REVISION=\"$revision\"" \
        -I"$source_dir/include" -I"$source_dir/src" \
        "$probe_dir/analytical-scale.cpp" \
        "$build_root/$variant/libglifistore_engine.a" "$build_root/$variant/libglifistore_storage.a" \
        "$build_root/$variant/libglifistore_grammar.a" "$build_root/$variant/libglifistore_foundation.a" \
        -framework CoreFoundation -o "$probe_dir/$variant"
done
