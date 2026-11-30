"""Measure checked process RSS with exactly one engine per invocation."""

import json
from pathlib import Path
import re
import subprocess
import sys

baseline, candidate, scratch = [Path(argument).resolve() for argument in sys.argv[1:]]
peak = re.compile(r"^\s*(\d+)\s+maximum resident set size\s*$", re.MULTILINE)
for rows in (50_000, 100_000):
    for mode in ("memory", "file"):
        for pair in range(1, 10):
            runners = (("baseline", baseline), ("candidate", candidate))
            if pair % 2 == 0:
                runners = tuple(reversed(runners))
            for variant, runner in runners:
                args = ["/usr/bin/time", "-l", str(runner), "glifistore",
                        "--mode", mode, "--rows", str(rows), "--samples", "1"]
                if mode == "file":
                    args += ["--directory", str(scratch)]
                completed = subprocess.run(args, check=True, capture_output=True, text=True)
                observation = json.loads(completed.stdout)
                sizes = peak.findall(completed.stderr)
                assert len(sizes) == 1 and int(sizes[0]) > 0
                assert observation["verified"] and observation["wal_bytes_after_close"] == 0
                assert not any(scratch.iterdir())
                print(json.dumps({
                    "variant": variant, "mode": mode, "rows": rows, "pair": pair,
                    "rss_bytes": int(sizes[0]), "measurement": observation, "time_l": completed.stderr,
                }), flush=True)
