#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Replay affected engine concurrency cases from the native test inventory."""

import json
import os
from pathlib import Path
import subprocess
import sys


build = Path(sys.argv[1]).resolve(strict=True)
tests = json.loads(subprocess.check_output([
    "ctest", "--test-dir", str(build), "--show-only=json-v1", "-L", "concurrency"
]))["tests"]
selected = [test for test in tests if test.get("command") and
            Path(test["command"][0]).name == "glifistore_engine_tests"]
if not selected:
    raise ValueError("Missing engine concurrency cases")
for test in selected:
    print("RUN", test["name"], test["command"], flush=True)
    directory = next((prop["value"] for prop in test["properties"]
                      if prop["name"] == "WORKING_DIRECTORY"), str(build))
    result = subprocess.run(test["command"], cwd=directory,
                            env={**os.environ, "TSAN_OPTIONS": "halt_on_error=1"},
                            timeout=300, check=False)
    print("RESULT", test["name"], result.returncode, flush=True)
    if result.returncode:
        sys.exit(result.returncode)
print("Passed", len(selected), "of", len(selected), flush=True)
