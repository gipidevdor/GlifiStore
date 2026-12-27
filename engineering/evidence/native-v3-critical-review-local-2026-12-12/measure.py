#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare the published and revised V3 releases with the complete scale oracle."""

import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import runpy
import sys

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
SCALE = runpy.run_path(str(HERE.parent / "native-v3-storage-gaps-local-2026-12-12" / "run.py"))
LAYOUTS = ("delta", "consolidated")
SAMPLES = 5


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    roles = ("prior", "revised", "prior_point", "revised_point")
    for name in (*roles, "scratch", "output"):
        parser.add_argument("--" + name.replace("_", "-"), required=True,
                            type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    binaries = {role: getattr(args, role) for role in roles}
    identities = {role: SCALE["manifest"](binary) for role, binary in binaries.items()}

    observations = []
    for rows in (10_000, 100_000, 1_000_000):
        for pair in range(1, SAMPLES + 1):
            order = ("prior", "revised") if pair % 2 else ("revised", "prior")
            layouts = LAYOUTS if pair % 2 else LAYOUTS[::-1]
            for layout in layouts:
                arms = [SCALE["scale"](binaries[variant], variant, layout, rows, pair, args.scratch)
                        for variant in order]
                SCALE["require"](arms[0]["main_bytes"] == arms[1]["main_bytes"],
                                 "the rollback fixture changed the final main extent")
                observations.extend(arms)
            observations.append(SCALE["scale"](args.revised, "reference", "reference",
                                                rows, pair, args.scratch))
    for variant in ("revised", "prior"):
        observations.extend(SCALE["point"](binaries[variant + "_point"], variant, 100_000, args.scratch))

    SCALE["require"](all(SCALE["manifest"](binary) == identities[role]
                         for role, binary in binaries.items()), "a timed binary changed")
    launch = SCALE["launch"]
    environment = dict(
        recorded_at_utc=datetime.now(timezone.utc).isoformat(timespec="seconds"),
        host=launch(["sw_vers"]).strip(), cpu=launch(["sysctl", "-n", "machdep.cpu.brand_string"]).strip(),
        memory_bytes=int(launch(["sysctl", "-n", "hw.memsize"])),
        architecture=launch(["uname", "-m"]).strip(),
        compiler=launch(["xcrun", "clang++", "--version"]).strip(),
        prior_revision=launch(["git", "rev-parse", "HEAD"]).strip(),
        samples=SAMPLES, binaries=identities)
    (args.output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n", encoding="utf-8")
    SCALE["write_jsonl"](args.output / "raw.jsonl.gz", observations)
    SCALE["summarize"](args.output / "summary.csv", observations)


if __name__ == "__main__":
    main()
