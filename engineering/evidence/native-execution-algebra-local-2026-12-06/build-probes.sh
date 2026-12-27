#!/bin/bash
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail
d=$1
root=$2
adapter="$root/engineering/evidence/native-reference-complete-local-2026-12-01/build-adapter.py"
probe="$d/probes"
python3 "$adapter" "$d/release" "$probe/sources/reads/text-reads.cpp" "$probe/current/reads"
python3 "$adapter" "$d/release" "$probe/sources/writes/text-key-writes.cpp" "$probe/current/writes"
python3 "$adapter" "$d/release" "$probe/sources/select_rss.cpp" "$probe/current/rss"
python3 - "$d" <<'PY'
import json
from pathlib import Path
import subprocess
import sys
scratch = Path(sys.argv[1])
probes = scratch / "probes"
versions = {name: (scratch / name).read_text().splitlines()[0] for name in ("identity", "base")}
for name, path in (("reads", "reads/text-reads"), ("writes", "writes/text-key-writes"), ("rss", "select_rss")):
    argv = json.loads((probes / "sources" / f"{path}.build-argv.json").read_text())
    assert any(versions["identity"] in arg for arg in argv)
    current = probes / "current" / f"{name}.build-argv.json"
    current.write_text(json.dumps(argv, indent=2) + "\n")
    prior = [
        arg.replace(versions["identity"], versions["base"]).replace("/current/", "/prior/")
        for arg in argv
    ]
    for index, value in enumerate(prior):
        library = Path(value)
        if library.name.startswith("libglifistore_") and library.suffix == ".a":
            prior[index] = str(scratch / "baseline" / library.name)
    (probes / "prior" / f"{name}.build-argv.json").write_text(json.dumps(prior, indent=2) + "\n")
    subprocess.run(prior, check=True)
PY
