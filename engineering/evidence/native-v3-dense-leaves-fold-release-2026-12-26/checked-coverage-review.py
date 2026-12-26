#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause
"""Review independently instrumented executable scopes for exact changed-source obligations."""

import argparse
from bisect import bisect_left
import csv
from functools import cache
import hashlib
import json
from pathlib import Path
import re
import subprocess

BASELINE = "96df6ca639d4dd1dd84b3ba636d48eabe1f3564f"
# These V3 declaration and enumeration additions have no standalone execution
# obligation. Preserve every emitted map for them, including inline neighbours.
DECLARATIONS = {
    "include/glifistore/database.hpp": "Public release operation declaration and contract",
    "src/storage/paged/file.hpp": "Internal serialized release operation declaration",
    "src/storage/paged/reclamation_census.hpp": "Absent-run visitor alias and traversal declaration",
    "src/vfs/fault_hook.hpp": "Fault operation enumeration with the sparse range outcome",
}
# Each changed implementation must have at least one independently detailed
# executable mapping. An individual zero count remains an explicit obligation.
IMPLEMENTATIONS = (
    "src/catalog/paged_catalog_reader.cpp",
    "src/catalog/paged_catalog_writer.cpp",
    "src/core/database.cpp",
    "src/execution/executor.cpp",
    "src/platform/darwin_file.hpp",
    "src/storage/paged/file.cpp",
    "src/storage/paged/reclamation_census.cpp",
    "src/storage/paged/row_cursor.cpp",
    "src/storage/paged/rows.hpp",
    "src/vfs/native_file.hpp",
)
TARGETS = (
    "glifistore_engine_tests",
    "glifistore_relational_integration_tests",
    "glifistore_reference_workloads",
    "glifistore_v3_public_database_tests",
    "glifistore_catalog_tests",
    "glifistore_paged_catalog_writer_tests",
    "glifistore_paged_catalog_writer_values_tests",
    "glifistore_paged_catalog_reader_tests",
    "glifistore_paged_row_cursor_tests",
    "glifistore_paged_row_update_tests",
    "glifistore_paged_storage_tests",
    "glifistore_paged_fault_tests",
    "glifistore_concurrent_writer_fault_tests",
    "glifistore_concurrent_writer_tests",
    "glifistore_vfs_tests",
    "glifistore_macos_sync_tests",
)
METRICS = ("lines", "functions", "regions", "branches")


def changed_lines(root, baseline):
    """Use exact added/replacement line intervals; declarations without maps remain visible."""
    command = ["git", "diff", "--unified=0", "--no-ext-diff", baseline, "--", "src", "include"]
    diff = subprocess.check_output(command, cwd=root)
    changes = {}
    path = None
    for line in diff.decode("utf-8").splitlines():
        if line.startswith("+++ b/"):
            path = line[6:]
        if line == "+++ /dev/null":
            path = None
        match = re.match(r"^@@ .*? \+(\d+)(?:,(\d+))? @@", line)
        if match and path:
            first = int(match.group(1))
            count = int(match.group(2)) if match.group(2) is not None else 1
            changes.setdefault(path, set()).update(range(first, first + count))
    untracked = subprocess.check_output(["git", "ls-files", "--others", "--exclude-standard", "src", "include"],
                                        cwd=root, text=True).splitlines()
    for path in untracked:
        changes[path] = set(range(1, len((root / path).read_text().splitlines()) + 1))
    revision = source_revision(root)
    if revision != baseline:
        raise RuntimeError(f"Expected exact prior revision {baseline}, got {revision}")
    expected = set(IMPLEMENTATIONS) | set(DECLARATIONS)
    if set(changes) != expected or any(not lines for lines in changes.values()):
        raise RuntimeError(f"Candidate production inventory differs: {sorted(set(changes) ^ expected)}")
    return {path: sorted(lines) for path, lines in sorted(changes.items())}, hashlib.sha256(diff).hexdigest()


def source_revision(root):
    return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip()


def first_inside(lines, first, last):
    """Return the earliest literal changed source line intersecting the mapped interval."""
    pos = bisect_left(lines, first)
    return lines[pos] if pos < len(lines) and lines[pos] <= last else None


@cache
def source_path(root, filename):
    resolved = Path(filename).resolve()
    return str(resolved.relative_to(root)) if resolved.is_relative_to(root) else str(resolved)


@cache
def source_lines(root, path):
    return (root / path).read_text().splitlines()


def collect_summaries(root, coverage, output, changes):
    mapped = {}
    with (output / "checked-coverage-files.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["binary", "source", "changed_source_lines", *(f"{metric}_{kind}" for metric in METRICS
                        for kind in ("covered", "mapped"))])
        for path in sorted(coverage.glob("reports/*/summary.json")):
            executable = path.parent.name
            report = json.loads(path.read_text())["data"][0]
            mapped[executable] = set()
            for source in report["files"]:
                relative = source_path(root, source["filename"])
                if relative not in changes:
                    continue
                count = source["summary"]
                values = [value for metric in METRICS for value in (count[metric]["covered"], count[metric]["count"])]
                writer.writerow([executable, relative, len(changes[relative]), *values])
                mapped[executable].add(relative)
    if not mapped:
        raise RuntimeError("No native executable summaries found")
    missing = set(TARGETS) - set(mapped)
    if missing:
        raise RuntimeError(f"Missing expected native scopes: {sorted(missing)}")
    return mapped


def export_detail(root, build, coverage, output, changes, mapped):
    target_details = {}
    function_scopes = {name: set() for name in changes}
    with (output / "checked-coverage-functions.csv").open("w", newline="") as functions_file, \
         (output / "checked-coverage-uncovered-branches.csv").open("w", newline="") as branches_file, \
         (output / "checked-coverage-detail-invocations.jsonl").open("w") as invocations:
        functions = csv.writer(functions_file, lineterminator="\n")
        branches = csv.writer(branches_file, lineterminator="\n")
        functions.writerow(["binary", "source", "first_changed_mapped_line", "function_name", "call_count",
                            "changed_regions_executed", "changed_regions_mapped",
                            "changed_branch_directions_executed", "changed_branch_directions_mapped",
                            "function_branch_directions_executed", "function_branch_directions_mapped"])
        branches.writerow(["binary", "source", "branch_line", "column", "first_changed_line", "function_name",
                           "true_count", "false_count", "changed_source_text"])
        for executable in TARGETS:
            paths = sorted(mapped[executable])
            target_details[executable] = {"mapped_changed_sources": paths,
                                          "unmapped_changed_sources": sorted(set(changes) - set(paths)),
                                          "functions": 0, "uncovered_branches": 0}
            detail = target_details[executable]
            if not paths:
                print(f"{executable}: no mapped changed sources", flush=True)
                continue
            profile = coverage / "reports" / executable / "coverage.profdata"
            if not profile.is_file():
                raise RuntimeError(f"Missing expected profile: {profile}")
            argv = ["xcrun", "llvm-cov", "export", str(build / executable), f"--instr-profile={profile}",
                    "--num-threads=2", "--debuginfod=false", "--check-binary-ids", "--skip-expansions",
                    "--sources", *(str(root / name) for name in paths)]
            process = subprocess.run(argv, capture_output=True, timeout=180, check=False)
            invocations.write(json.dumps({"command": argv, "returncode": process.returncode,
                                          "stderr": process.stderr.decode("utf-8", errors="replace")}) + "\n")
            invocations.flush()
            if process.returncode != 0 or process.stderr:
                raise RuntimeError(f"Unexpected export diagnostics for {executable}: {process.stderr!r}")
            report = json.loads(process.stdout)["data"][0]
            for function in report["functions"]:
                filenames = function["filenames"]
                regions_by_path = {}
                for region in function["regions"]:
                    first, _, last, _, count, file_id, _, kind = region
                    if kind != 0:
                        continue
                    path = source_path(root, filenames[file_id])
                    if path not in paths:
                        continue
                    overlap = first_inside(changes[path], first, last)
                    if overlap is not None:
                        regions_by_path.setdefault(path, []).append((overlap, count))
                branches_by_path = {}
                for branch in function["branches"]:
                    first, col, last, _, true_count, false_count, file_id, _, _ = branch
                    path = source_path(root, filenames[file_id])
                    if path not in paths:
                        continue
                    overlap = first_inside(changes[path], first, last)
                    branches_by_path.setdefault(path, []).append((first, col, overlap, true_count, false_count))
                changed_branch_paths = {path for path, entries in branches_by_path.items()
                                        if any(overlap is not None for _, _, overlap, _, _ in entries)}
                for path in sorted(set(regions_by_path) | changed_branch_paths):
                    regions = regions_by_path.get(path, [])
                    all_directions = []
                    changed_directions = []
                    first_lines = [overlap for overlap, _ in regions]
                    for first, col, overlap, true_count, false_count in branches_by_path.get(path, []):
                        all_directions.extend((true_count, false_count))
                        if overlap is None:
                            continue
                        first_lines.append(overlap)
                        changed_directions.extend((true_count, false_count))
                        if true_count == 0 or false_count == 0:
                            line = source_lines(root, path)[overlap - 1].strip()
                            branches.writerow([executable, path, first, col, overlap, function["name"],
                                               true_count, false_count, line])
                            detail["uncovered_branches"] += 1
                    functions.writerow([executable, path, min(first_lines), function["name"], function["count"],
                                        sum(count > 0 for _, count in regions), len(regions),
                                        sum(count > 0 for count in changed_directions), len(changed_directions),
                                        sum(count > 0 for count in all_directions), len(all_directions)])
                    function_scopes[path].add(executable)
                    detail["functions"] += 1
            print(f"{executable}: {len(paths)} changed-source file maps, {detail['functions']} function records, "
                  f"{detail['uncovered_branches']} changed mapped branch records with a zero direction", flush=True)
    absent = [name for name in IMPLEMENTATIONS if not function_scopes[name]]
    if absent:
        raise RuntimeError(f"Missing detailed changed implementation mappings: {absent}")
    return target_details, {name: sorted(scopes) for name, scopes in function_scopes.items()}


def digest_sources(root, changes):
    return {path: hashlib.sha256((root / path).read_bytes()).hexdigest() for path in changes}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--baseline", default=BASELINE, choices=(BASELINE,))
    args = parser.parse_args()
    root, build, output = args.root.resolve(), args.build.resolve(), args.output.resolve()
    coverage = build / "verification" / "coverage"
    output.mkdir(parents=True, exist_ok=True)
    changes, diff_digest = changed_lines(root, args.baseline)
    before = digest_sources(root, changes)
    mapped = collect_summaries(root, coverage, output, changes)
    print(f"{len(mapped)} native executable scopes; {len(changes)} changed production paths", flush=True)
    detail, scopes = export_detail(root, build, coverage, output, changes, mapped)
    if (changes, diff_digest) != changed_lines(root, args.baseline) or before != digest_sources(root, changes):
        raise RuntimeError("Source identity changed during coverage review")
    (output / "checked-coverage-changed-lines.json").write_text(json.dumps({"prior_revision": args.baseline,
        "production_diff_sha256": diff_digest, "sources": {path: {"sha256": before[path], "lines": lines}
        for path, lines in changes.items()}, "all_scope_file_maps": {binary: sorted(paths) for binary, paths in mapped.items()},
        "declarations": DECLARATIONS, "changed_function_scopes": scopes,
        "detailed_scopes": detail, "llvm_cov_version": subprocess.check_output(["xcrun", "llvm-cov", "--version"], text=True),
        "notes": "Whole-file counts within distinct binaries; changed lines overlap code and branch mappings, including templates. No combined percentage or MC/DC conclusion."}, indent=2) + "\n")
    print(f"{len(IMPLEMENTATIONS)} changed implementations mapped; {len(DECLARATIONS)} declaration-only changes retained", flush=True)
    print("Exact production source diff and file digests stable; per-binary scopes remain separate", flush=True)


if __name__ == "__main__":
    main()
