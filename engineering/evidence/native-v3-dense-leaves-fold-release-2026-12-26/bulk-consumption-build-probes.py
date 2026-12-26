#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Bind the durable bulk replacement measurement to exact prior and candidate native archives."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def check_source_manifest(source, manifest):
    paths = set()
    for line in manifest.read_text().splitlines():
        expected, name = line.split("  ", 1)
        relative = Path(name)
        require(name not in paths and not relative.is_absolute() and ".." not in relative.parts,
                "invalid native source inventory")
        file = source / relative
        require(file.is_file() and not file.is_symlink() and digest(file) == expected,
                f"source inventory differs: {file}")
        paths.add(name)
    require(paths, "empty native source inventory")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("arm", choices=("prior", "candidate"))
    parser.add_argument("manifest", type=Path)
    args = parser.parse_args()
    scratch = args.scratch.resolve()
    source = scratch / args.arm
    build = scratch / f"{args.arm}-build"
    probe = scratch / "bulk-consumption-probe.cpp"
    binary = scratch / f"bulk-consumption-{args.arm}"
    check_source_manifest(source, args.manifest)
    archives = {name: build / f"libglifistore_{name}.a"
                for name in ("engine", "storage", "grammar", "foundation")}
    archive_sha = {str(path): digest(path) for path in archives.values()}
    command = ["/usr/bin/c++", "-O3", "-DNDEBUG", "-std=c++23", "-arch", "arm64",
               "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-Wconversion", "-Wshadow",
               "-Wold-style-cast", "-Wimplicit-fallthrough", "-Werror=unused-result",
               *(f"-I{source / name}" for name in ("include", "src", "benchmarks")),
               "-isystem", "/opt/homebrew/opt/sqlite/include", str(probe), str(archives["engine"]),
               "/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib", str(archives["storage"]),
               str(archives["grammar"]), str(archives["foundation"]), "-framework", "CoreFoundation",
               "-o", str(binary)]
    result = subprocess.run(command, capture_output=True, text=True, timeout=180, check=False)
    (scratch / f"bulk-consumption-{args.arm}-build.log").write_text(result.stdout + result.stderr)
    require(result.returncode == 0 and not result.stderr, f"native {args.arm} bulk probe build failed")
    check_source_manifest(source, args.manifest)
    require(all(digest(Path(path)) == checksum for path, checksum in archive_sha.items()),
            "native archive changed during link")
    identity = {"command": command, "binary_sha256": digest(binary), "archive_sha256": archive_sha,
                "production_source_manifest": {"name": f"{args.arm}-source-sha256.txt",
                                                "sha256": digest(args.manifest)},
                "included_header_sha256": {name: digest(source / name) for name in
                    ("benchmarks/reference_measurement.hpp", "benchmarks/reference_scale_sql.hpp",
                     "include/glifistore/database.hpp")}}
    (scratch / f"bulk-consumption-{args.arm}-identity.json").write_text(json.dumps(identity, indent=2) + "\n")
    if all((scratch / f"bulk-consumption-{arm}-identity.json").is_file() for arm in ("prior", "candidate")):
        complete = {arm: json.loads((scratch / f"bulk-consumption-{arm}-identity.json").read_text())
                    for arm in ("prior", "candidate")}
        complete["probe_source_sha256"] = digest(probe)
        (scratch / "bulk-consumption-build-identity.json").write_text(json.dumps(complete, indent=2) + "\n")
    print(f"{args.arm} bulk probe bound to verified native source and archives: {identity['binary_sha256']}")


if __name__ == "__main__":
    main()
