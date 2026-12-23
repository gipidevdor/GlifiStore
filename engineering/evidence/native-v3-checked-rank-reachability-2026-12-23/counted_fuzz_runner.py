#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Bound the supplemental counted-directory fuzz campaign and retain exact seed identities."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time


def require(condition, message):
    if not condition:
        raise ValueError(message)


def seed_bytes():
    for selector in range(12):
        data = bytearray((index * 37 + selector * 13) % 256 for index in range(80))
        data[0] = selector
        yield f"selector-{selector:02d}", bytes(data)
    yield "empty-tree-dead", bytes(80)
    data = bytearray(80)
    data[11] = 255
    data[12:80] = bytes(index % 65 for index in range(68))
    yield "maximum-counted-fanout", bytes(data)
    data = bytearray([1] * 80)
    data[32] = 15
    data[50] = 15
    yield "live-only-leaves", bytes(data)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir()
    binary = args.binary.resolve()
    with tempfile.TemporaryDirectory(prefix="counted-fuzz-", dir=args.scratch) as temporary:
        directory = Path(temporary)
        seeds = directory / "corpus"
        artifacts = directory / "artifacts"
        seeds.mkdir()
        artifacts.mkdir()
        identities = {}
        for name, value in seed_bytes():
            (seeds / name).write_bytes(value)
            identities[name] = {"sha256": hashlib.sha256(value).hexdigest(), "bytes": len(value)}
        (output / "counted-fuzz-seeds.json").write_text(json.dumps(identities, indent=2) + "\n")
        command = [str(binary), "-seed=475344", "-runs=10000", "-max_len=4096", "-max_total_time=20",
                   "-timeout=2", "-rss_limit_mb=512", f"-artifact_prefix={artifacts}/", str(seeds)]
        env = os.environ.copy()
        env.update({"ASAN_OPTIONS": "halt_on_error=1", "UBSAN_OPTIONS": "halt_on_error=1:print_stacktrace=1"})
        (output / "counted-fuzz-invocation.json").write_text(json.dumps({"argv": command,
            "sanitizer_environment": {key: env[key] for key in ("ASAN_OPTIONS", "UBSAN_OPTIONS")},
            "binary_sha256": hashlib.sha256(binary.read_bytes()).hexdigest()}, indent=2) + "\n")
        start = time.monotonic()
        with (output / "counted-fuzz.log").open("w") as log:
            try:
                status = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=60).returncode
            except subprocess.TimeoutExpired:
                log.write("\nSupplemental runner process timeout.\n")
                status = 124
        elapsed = time.monotonic() - start
        failures = list(artifacts.iterdir())
        if failures:
            for path in failures:
                require(path.is_file() and not path.is_symlink() and path.stat().st_size <= 4096,
                        "unexpected fuzz artifact extent or type")
                (output / path.name).write_bytes(path.read_bytes())
        files = [p for p in directory.rglob("*") if p.is_file()]
        allocated = sum(path.stat().st_blocks * 512 for path in files)
        (output / "counted-fuzz-cleanup.log").write_text(
            f"Removed only generated owned seed corpus and fuzz output directories after retaining any bounded failure artifacts.\n"
            f"Generated temporary files: {len(files)}\nLogical bytes: {sum(path.stat().st_size for path in files)}\n"
            f"Allocated bytes: {allocated}\n")
        log = (output / "counted-fuzz.log").read_text()
        done = re.search(r"Done (\d+) runs in (\d+) second\(s\)", log)
        require(status == 0 and not failures and done and
                "ERROR: AddressSanitizer" not in log and "runtime error:" not in log,
                "counted-directory fuzz failure; preserved logs and any bounded reproducer")
        runs = int(done.group(1))
        print(f"counted directory fuzz passed {runs} runs, elapsed {elapsed:.3f}s")
        (output / "counted-fuzz-summary.md").write_text(
            "# Bounded counted-directory codec fuzzing\n\n"
            f"The standalone LLVM sanitizer harness completed {runs:,} runs, with libFuzzer's reported active time "
            f"of {done.group(2)} seconds (process wall time {elapsed:.3f} s). Exit code 0; no failure artifacts. "
            "The harness composes two admitted compact leaves with gaps and tombstones, compares their separately "
            "encoded bytes and counted branch against independent little-endian decoding, verifies exact live ranks, "
            "and mutates count, owner, mode, height, child references, row location and extent with CRC resealing. "
            "It checks maximum fanout and first excess, zero-count subtrees, locally admissible balanced false count "
            "claims against reached child validation, and rank output reset. General SQL and file/WAL recovery have "
            "their separate verified profiles; this harness establishes bounded counted-directory codec and reached "
            "rank-path evidence only.\n\n"
            "[Invocation](counted-fuzz-invocation.json) · [Seed identities](counted-fuzz-seeds.json) · "
            "[Native fuzzer log](counted-fuzz.log).\n")


if __name__ == "__main__":
    main()
