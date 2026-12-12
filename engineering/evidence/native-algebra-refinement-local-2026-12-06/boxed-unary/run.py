# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

import json
from pathlib import Path
import statistics
import subprocess
import sys

repo, work = map(Path, sys.argv[1:])
compiler = "/usr/bin/clang++"
common = [
    compiler, "-std=c++23", "-O3", "-DNDEBUG", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
    "-I" + str(repo / "src"), "-I" + str(repo / "include"),
    "-I" + str(repo / "engineering/evidence/native-text-primary-local-2026-12-06/common"),
    str(work / "probe.cpp"), str(repo / "src/platform/packed_bigint_storage.cpp"),
]
commands = {}
for arm in ("prior", "current"):
    flags = ["-I" + str(work / "prior")] if arm == "prior" else []
    output = work / (arm + "-boxed-delete")
    command = [compiler, *flags, *common[1:], "-o", str(output)]
    subprocess.run(command, check=True)
    commands[arm] = command
(work / "commands.json").write_text(json.dumps(commands, indent=2) + "\n")

observations = []
for number in range(1, 16):
    order = ("prior", "current") if number % 2 else ("current", "prior")
    observation = {"pair": number, "order": order}
    for arm in order:
        probe = work / (arm + "-boxed-delete")
        observation[arm + "_median_ns"] = int(subprocess.check_output([probe], text=True))
    observations.append(observation)
(work / "observations.jsonl").write_text(
    "".join(json.dumps(item, sort_keys=True) + "\n" for item in observations)
)
ratios = [row["current_median_ns"] / row["prior_median_ns"] for row in observations]
for arm in ("prior", "current"):
    print(arm, "median ns", statistics.median(row[arm + "_median_ns"] for row in observations))
print("paired ratio", round(statistics.median(ratios), 5))
