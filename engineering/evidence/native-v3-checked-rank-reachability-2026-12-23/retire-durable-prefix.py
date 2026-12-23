#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Verify the complete historical evidence, then optionally retire its registered raw observations."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess


REVISION = "09592a75dd59c50775326f46dcb464c738d22ab7"
DIRECTORY = Path("engineering/evidence/native-v3-durable-prefix-2026-12-22")
ARCHIVE = f"https://github.com/gipidevdor/GlifiStore/blob/{REVISION}/{DIRECTORY.as_posix()}"
REGISTRY = Path("engineering/benchmark-retention.json")
EXPECTED = {
    "paired-raw.jsonl.gz", "paired-summary.csv", "durable-raw.jsonl", "durable-summary.csv",
    "prepared-raw.jsonl", "prepared-summary.csv", "bulk-raw.jsonl", "bulk-summary.csv",
    "typed-raw.jsonl", "typed-summary.csv", "compound-raw.jsonl", "compound-summary.csv",
}


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def git(root, *arguments):
    return subprocess.check_output(("git", "-C", str(root), *arguments))


def verified_inputs(root, prior):
    registry = json.loads((root / REGISTRY).read_text(encoding="utf-8"))
    registered = [item for item in registry["campaigns"] if item["directory"] == str(DIRECTORY)]
    require(len(registered) == 1 and set(registered[0]["results"]) == EXPECTED,
            "historical retirement population differs from the accepted registry")
    require(git(root, "rev-parse", f"{REVISION}^{{commit}}").decode().strip() == REVISION,
            "immutable historical revision differs")
    manifest_bytes = (root / DIRECTORY / "SHA256SUMS").read_bytes()
    require((prior / DIRECTORY / "SHA256SUMS").read_bytes() == manifest_bytes and
            git(root, "show", f"{REVISION}:{DIRECTORY}/SHA256SUMS") == manifest_bytes,
            "historical checksum manifest differs")
    checked = {}
    for line in manifest_bytes.decode("utf-8").splitlines():
        expected, name = line.split("  ", 1)
        path = DIRECTORY / name
        require(not Path(name).is_absolute() and ".." not in Path(name).parts and name not in checked,
                "invalid historical manifest member")
        data = (root / path).read_bytes()
        require(digest(data) == expected and (prior / path).read_bytes() == data and
                git(root, "show", f"{REVISION}:{path.as_posix()}") == data,
                f"archive or prior checksum differs: {name}")
        checked[name] = expected
    require(EXPECTED <= checked.keys(), "registered observation missing in checksum manifest")
    print(f"All {len(checked)} pre-retirement durable-prefix checksums independently match the working copy, detached prior tree and immutable local archive.")
    try:
        git(root, "merge-base", "--is-ancestor", REVISION, "origin/main")
    except subprocess.CalledProcessError:
        print("The historical commit is verified in local Git; the currently recorded remote main does not contain it.")
    else:
        print("The historical commit is contained in the recorded remote main.")
    print("File | logical bytes | allocated bytes | SHA-256 | Git blob")
    logical = allocated = 0
    for name in sorted(EXPECTED):
        path = DIRECTORY / name
        stat = (root / path).stat()
        blob = git(root, "rev-parse", f"{REVISION}:{path}").decode().strip()
        print(f"{name} | {stat.st_size} | {stat.st_blocks * 512} | {checked[name]} | {blob}")
        logical += stat.st_size
        allocated += stat.st_blocks * 512
    print(f"Verified historical raw population: {logical} logical B, {allocated} allocated B.")
    return checked


def draft_links(root):
    changes = {}
    for filename in ("README.md", "results.md", "compound-results.md"):
        path = DIRECTORY / filename
        old = (root / path).read_text(encoding="utf-8")
        current = old
        for name in sorted(EXPECTED):
            current = current.replace(f"]({name})", f"]({ARCHIVE}/{name})")
        if filename == "README.md":
            marker = "## Risultati accettati\n"
            note = ("## Archivio delle misure\n\nLa campagna storica è archiviata integralmente nella "
                    f"[revisione Git immutabile]({ARCHIVE}/README.md)\n`{REVISION}`. "
                    "I dodici file delle osservazioni finali e delle statistiche\nsono recuperabili da quel commit. "
                    "I sorgenti dei probe, i comandi, le impronte\noriginali, i rapporti e tutte le evidenze di correttezza "
                    "rimangono in questo checkout.\n\n")
            require(current.count(marker) == 1, "historical report heading differs")
            current = current.replace(marker, note + marker)
            for report in ("results.md", "compound-results.md"):
                current = current.replace(f"]({report})", f"]({ARCHIVE}/{report})")
        require(current != old, f"no retirement links reached in {path}")
        changes[path] = current
    for path in (Path("docs/README.md"), Path("docs/development/reference-comparison.md"),
                 Path("docs/doxygen/book-verification.md"), Path("docs/doxygen/performance.md")):
        old = (root / path).read_text(encoding="utf-8")
        current = old
        for report in ("README.md", "results.md"):
            for link in (f"../{DIRECTORY}/{report}", f"../../{DIRECTORY}/{report}",
                         f"https://github.com/gipidevdor/GlifiStore/blob/main/{DIRECTORY}/{report}"):
                current = current.replace(f"]({link})", f"]({ARCHIVE}/{report})")
        current = current.replace(f"[new paired campaign]({ARCHIVE}/README.md)",
                                  f"[historical paired campaign]({ARCHIVE}/README.md)")
        if current != old:
            changes[path] = current
    # The current campaign can retain its historical README link; the historical record remains present.
    return changes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--prior", type=Path, required=True)
    parser.add_argument("--apply", action="store_true", help="apply only after a newer campaign is accepted")
    args = parser.parse_args()
    root = args.root.resolve(strict=True)
    prior = args.prior.resolve(strict=True)
    require(root != prior, "distinct prior archive checkout required")
    checked = verified_inputs(root, prior)
    changes = draft_links(root)
    for path in changes:
        print(f"Historical link update: {path}")
    if not args.apply:
        print("Verification and draft only; no file changes applied.")
        return
    for path, content in changes.items():
        (root / path).write_text(content, encoding="utf-8")
    for name in sorted(EXPECTED):
        (root / DIRECTORY / name).unlink()
    remaining = []
    for name, old_digest in checked.items():
        if name in EXPECTED:
            continue
        path = DIRECTORY / name
        current_digest = digest((root / path).read_bytes())
        require(path in changes or current_digest == old_digest, f"unexpected retirement modification: {name}")
        remaining.append(f"{current_digest}  {name}\n")
    (root / DIRECTORY / "SHA256SUMS").write_text("".join(remaining), encoding="utf-8")
    for line in remaining:
        expected, name = line.rstrip("\n").split("  ", 1)
        require(digest((root / DIRECTORY / name).read_bytes()) == expected, f"retained checksum differs: {name}")
    print(f"Removed only {len(EXPECTED)} registered observations/statistics files; {len(remaining)} retained checksums validated.")
    print("Retention registry and project metadata deliberately left for the accepted campaign publication transaction.")


if __name__ == "__main__":
    main()
