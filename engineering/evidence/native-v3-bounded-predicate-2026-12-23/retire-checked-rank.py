#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Archive the third retained campaign through the exact preceding Git checkpoint."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess

REVISION = "e4eaa61778a197b414dfc7f7d25bacf2b0c3286d"
DIRECTORY = Path("engineering/evidence/native-v3-checked-rank-reachability-2026-12-23")
REGISTRY = Path("engineering/benchmark-retention.json")


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def git(*args):
    return subprocess.check_output(("git", *args))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    root = Path.cwd()
    revision = git("rev-parse", REVISION).decode().strip()
    archive = f"https://github.com/gipidevdor/GlifiStore/blob/{revision}/{DIRECTORY}"
    registry = json.loads(REGISTRY.read_text(encoding="utf-8"))
    old = [entry for entry in registry["campaigns"] if entry["directory"] == str(DIRECTORY)]
    require(len(old) == 1 and len(old[0]["results"]) == 10, "unexpected historical population")
    results = set(old[0]["results"])
    manifest = DIRECTORY / "SHA256SUMS"
    require(manifest.read_bytes() == git("show", f"{revision}:{manifest}"), "historical manifest differs")
    verified = {}
    for line in manifest.read_text(encoding="utf-8").splitlines():
        expected, name = line.split("  ", 1)
        require(name not in verified and not Path(name).is_absolute() and ".." not in Path(name).parts,
                "invalid historical manifest path")
        p = DIRECTORY / name
        data = p.read_bytes()
        require(digest(data) == expected and git("show", f"{revision}:{p}") == data,
                f"historical archive differs from working file: {name}")
        verified[name] = expected
    require(results <= verified.keys(), "missing archived results")
    allocated = sum((DIRECTORY / name).stat().st_blocks * 512 for name in results)
    logical = sum((DIRECTORY / name).stat().st_size for name in results)
    print(f"Verified {len(verified)} historical checksums in immutable local revision {revision}.")
    print(f"Raw population: {len(results)} files, {logical} logical bytes, {allocated} allocated bytes.")
    changes = {}
    for path in DIRECTORY.glob("*.md"):
        original = path.read_text(encoding="utf-8")
        current = original
        for name in results:
            current = current.replace(f"]({name})", f"]({archive}/{name})")
        if path.name == "README.md":
            marker = "## Campagne accettate\n"
            require(current.count(marker) == 1, "missing historical heading")
            note = ("## Archivio delle misure\n\nLa campagna storica completa è conservata nella "
                    f"[revisione Git immutabile]({archive}/README.md) `{revision}`. "
                    "I dieci file di osservazioni e statistiche sono recuperabili da quel commit. "
                    "I rapporti, i sorgenti dei probe, i comandi e le evidenze di correttezza "
                    "rimangono in questo checkout.\n\n")
            current = current.replace(marker, note + marker)
            for report in ("results.md", "cold-writer-results.md", "reclamation-results.md", "packed-join-results.md", "rank-results.md"):
                current = current.replace(f"]({report})", f"]({archive}/{report})")
        if current != original:
            changes[path] = current
    for path in (root / "docs").rglob("*.md"):
        if path.name == "status.md":
            continue  # Generated evidence index retains valid local evidence paths.
        original = path.read_text(encoding="utf-8")
        current = original
        for report in ("README.md", "results.md", "cold-writer-results.md", "reclamation-results.md", "packed-join-results.md", "rank-results.md", *sorted(results)):
            for link in (f"../{DIRECTORY}/{report}", f"../../{DIRECTORY}/{report}", f"../../../{DIRECTORY}/{report}",
                         f"https://github.com/gipidevdor/GlifiStore/blob/main/{DIRECTORY}/{report}"):
                current = current.replace(f"]({link})", f"]({archive}/{report})")
        if current != original:
            changes[path] = current
    for path in sorted(changes):
        print(f"Historical link update: {path}")
    if not args.apply:
        print("Verified archive only; retained population unchanged.")
        return
    for path, content in changes.items():
        path.write_text(content, encoding="utf-8")
    for name in sorted(results):
        (DIRECTORY / name).unlink()
    remaining = []
    for name, old_digest in verified.items():
        if name in results:
            continue
        p = DIRECTORY / name
        current_digest = digest(p.read_bytes())
        require(p in changes or current_digest == old_digest, f"unexpected archived modification: {name}")
        remaining.append(f"{current_digest}  {name}\n")
    manifest.write_text("".join(remaining), encoding="utf-8")
    print(f"Retired {len(results)} registered raw and summary files; preserved {len(remaining)} checksums.")


if __name__ == "__main__":
    main()
