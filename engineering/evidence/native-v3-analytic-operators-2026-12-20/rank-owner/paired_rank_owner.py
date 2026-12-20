#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare initial, reopened and repeated rank reads from the existing paired Release archives."""

import argparse
import csv
import hashlib
import json
import shlex
import statistics
import subprocess
import tempfile
from pathlib import Path


SIZES = (1_000, 10_000, 100_000)
PAIRS = 3
REPEATS = 3
ARMS = (("prior", "delta"), ("candidate", "delta"),
        ("prior", "consolidated"), ("candidate", "consolidated"))
STAGES = ("initial_live", "reopened_first", "reopened_repeat")
METRICS = ("ns", "current_before_bytes", "current_after_bytes", "peak_after_bytes")
TARGET = "glifistore_reference_workloads"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def capture(argv, cwd, timeout=60):
    result = subprocess.run(argv, cwd=cwd, timeout=timeout, capture_output=True, text=True, check=True)
    require(len(result.stdout) <= 2 * 1024 * 1024 and len(result.stderr) <= 2 * 1024 * 1024,
            "oversized command output")
    require(not result.stderr.strip(), result.stderr)
    return result.stdout.strip()


def record_command(stream, argv, cwd, phase):
    print(json.dumps({"phase": phase, "cwd": str(cwd), "argv": list(map(str, argv))}),
          file=stream, flush=True)


def verify_release(source, build, paired, name):
    manifest = paired / f"{name}-source-sha256.txt"
    environment = json.loads((paired / "environment.json").read_text())
    attestation = environment["arms"][name]
    require(sha(manifest) == attestation["source_manifest_sha256"], "source manifest identity changed")
    for line in manifest.read_text().splitlines():
        digest, relative = line.split("  ", 1)
        path = source / relative
        require(path.is_file() and not path.is_symlink() and sha(path) == digest,
                f"source changed: {name}/{relative}")
    require(capture(("git", "rev-parse", "HEAD"), source) == attestation["revision"], "revision differs")
    require(attestation["build"]["CMAKE_BUILD_TYPE"] == "Release", "not the admitted Release build")
    require(sha(build / "compile_commands.json") == attestation["compile_commands_sha256"],
            "compile commands changed")
    for filename, digest in attestation["archives"].items():
        require(sha(build / filename) == digest, f"archive changed: {name}/{filename}")
    require(sha(build / TARGET) == attestation["binaries"][TARGET]["sha256"], "campaign binary changed")
    return attestation


def build_probe(source, build, probe, binary, commands):
    entries = json.loads((build / "compile_commands.json").read_text())
    original = source / "benchmarks" / "reference_workloads.cpp"
    (entry,) = [item for item in entries if Path(item["file"]) == original]
    compile_argv = shlex.split(entry["command"])
    require(Path(entry["directory"]) == build and "-O3" in compile_argv and "-DNDEBUG" in compile_argv and
            "-std=c++23" in compile_argv and compile_argv[compile_argv.index("-arch") + 1] == "arm64",
            "candidate compile coordinates differ")
    output = compile_argv.index("-o") + 1
    original_object = compile_argv[output]
    private_object = binary.with_suffix(".o")
    compile_argv[output] = str(private_object)
    source_index = compile_argv.index("-c") + 1
    require(Path(compile_argv[source_index]) == original, "original probe translation unit differs")
    compile_argv[source_index] = str(probe)
    compile_argv.extend(("-I", str(original.parent)))
    record_command(commands, compile_argv, build, "compile")
    capture(compile_argv, build, 300)

    # Reuse the admitted Ninja link command, changing only the entry object and output path.
    listing = ["ninja", "-t", "commands", TARGET]
    link_template = capture(listing, build).splitlines()[-1]
    record_command(commands, listing, build, "link_template")
    parts = shlex.split(link_template)
    require(parts[:2] == [":", "&&"] and parts[-2:] == ["&&", ":"], "unexpected native link wrapper")
    link_argv = parts[2:-2]
    require(link_argv.count(original_object) == 1, "native link entry object differs")
    link_argv[link_argv.index(original_object)] = str(private_object)
    output = link_argv.index("-o") + 1
    require(link_argv[output] == TARGET, "native link output differs")
    link_argv[output] = str(binary)
    record_command(commands, link_argv, build, "link")
    capture(link_argv, build, 300)
    require(capture(("lipo", "-archs", str(binary)), build) == "arm64", "probe is not native arm64")
    linkage = capture(("otool", "-L", str(binary)), build).splitlines()[1:]
    require(linkage == capture(("otool", "-L", str(build / TARGET)), build).splitlines()[1:],
            "probe runtime dependencies differ")
    return {"sha256": sha(binary), "object_sha256": sha(private_object), "linkage": linkage,
            "compile_argv": compile_argv, "link_argv": link_argv}


def check_observation(record, layout, rows):
    require(record.get("status") == "ok" and record.get("oracle") == "verified" and
            record.get("engine") == layout and record.get("rows") == rows and
            record.get("operations") == REPEATS, "rank observation identity differs")
    require(type(record["main_bytes"]) is int and record["main_bytes"] > 0 and record["wal_bytes"] == 0,
            "rank fixture did not end durable")
    for metric in ("setup_open_ns", "setup_load_ns", "setup_commit_ns", "consolidate_ns", "reopen_ns"):
        require(type(record[metric]) is int and record[metric] >= 0, f"invalid {metric}")
    observations = record["observations"]
    require([entry["stage"] for entry in observations] == list(STAGES[:2]) + [STAGES[2]] * REPEATS,
            "missing, reordered or excess rank observations")
    peak = 0
    for entry in observations:
        require(entry["checked_rows"] == min(rows, 128), "rank oracle cardinality differs")
        for metric in (*METRICS, "peak_before_bytes"):
            require(type(entry[metric]) is int and entry[metric] > 0, f"invalid {metric}")
        require(peak <= entry["peak_before_bytes"] <= entry["peak_after_bytes"] and
                entry["current_before_bytes"] <= entry["peak_before_bytes"] and
                entry["current_after_bytes"] <= entry["peak_after_bytes"], "invalid RSS observation")
        peak = entry["peak_after_bytes"]
    return {(stage, metric): statistics.median(entry[metric] for entry in observations if entry["stage"] == stage)
            for stage in STAGES for metric in METRICS}


def summarize(writer, samples, rows):
    for layout in ("delta", "consolidated"):
        for stage in STAGES:
            for metric in METRICS:
                before = [sample[stage, metric] for sample in samples["prior", layout]]
                after = [sample[stage, metric] for sample in samples["candidate", layout]]
                ratios = [new / old for old, new in zip(before, after)]
                writer.writerow((rows, layout, stage, metric, PAIRS, statistics.median(before),
                                 statistics.median(after), min(ratios), statistics.median(ratios), max(ratios)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("candidate-source", "iteration", "output"):
        parser.add_argument("--" + name, type=lambda s: Path(s).resolve(), required=True)
    args = parser.parse_args()
    root, iteration, output = args.candidate_source, args.iteration, args.output
    require(capture(("uname", "-s"), root) == "Darwin" and capture(("uname", "-m"), root) == "arm64",
            "native Apple arm64 is required")
    sources = {"prior": iteration / "prior-source", "candidate": root}
    builds = {arm: iteration / f"{arm}-release" for arm in sources}
    paired = iteration / "paired-results"
    require((paired / "outcome.json").is_file(), "finish and accept the main paired campaign first")
    require(output.parent.is_dir() and not output.exists(), "fresh output directory is required")
    probe = Path(__file__).with_name("rank_owner_probe.cpp").resolve()
    formatter = root / ".tools" / "venv" / "bin" / "clang-format"
    version = capture((str(formatter), "--version"), root)
    require(version == f"clang-format version {(root / '.clang-format-version').read_text().strip()}",
            "formatter version differs from the pinned release")
    check_format = [str(formatter), f"--style=file:{root / '.clang-format'}", "--Werror",
                    "--fail-on-incomplete-format", "--dry-run", str(probe)]
    capture(check_format, root)
    attestations = {arm: verify_release(sources[arm], builds[arm], paired, arm) for arm in sources}
    require(attestations["prior"]["build"] == attestations["candidate"]["build"], "Release flags differ")
    output.mkdir()
    initial_hashes = {"source": sha(probe), "runner": sha(Path(__file__)),
                      "configuration": sha(root / ".clang-format")}
    environment = {"paired_campaign_environment_sha256": sha(paired / "environment.json"),
                   "host": capture(("sysctl", "-n", "hw.model"), root),
                   "macos": capture(("sw_vers",), root), "formatter": version, "probe_hashes": initial_hashes,
                   "rows": SIZES, "pairs": PAIRS, "reopened_repeats": REPEATS,
                   "measurement": "owning SELECT latency excluding setup and oracle; process RSS before and after; "
                                  "new native owner on reopen, filesystem cache uncontrolled",
                   "arms": attestations}
    with tempfile.TemporaryDirectory(prefix="rank-owner-bin-", dir=iteration) as binary_dir, \
            (output / "commands.jsonl").open("x") as commands, \
            (output / "rank-owner-raw.jsonl").open("x") as raw, \
            (output / "rank-owner-summary.csv").open("x", newline="") as summary:
        record_command(commands, check_format, root, "format_check")
        binaries = {arm: Path(binary_dir) / f"rank-{arm}" for arm in sources}
        environment["probes"] = {arm: build_probe(sources[arm], builds[arm], probe, binaries[arm], commands)
                                 for arm in sources}
        (output / "environment.json").write_text(json.dumps(environment, indent=2) + "\n")
        writer = csv.writer(summary, lineterminator="\n")
        writer.writerow(("rows", "engine", "stage", "metric", "pairs", "prior_median", "candidate_median",
                         "min_candidate_over_prior", "median_candidate_over_prior", "max_candidate_over_prior"))
        accepted = 0
        for rows in SIZES:
            samples = {arm: [] for arm in ARMS}
            for pair in range(PAIRS):
                shift = pair % len(ARMS)
                for position, (arm, layout) in enumerate(ARMS[shift:] + ARMS[:shift]):
                    print(f"rank-owner {rows} {pair + 1}/{PAIRS} {arm} {layout}", flush=True)
                    with tempfile.TemporaryDirectory(prefix="rank-owner-fixture-", dir=iteration) as fresh:
                        argv = [str(binaries[arm]), layout, "analytic", str(rows), str(REPEATS),
                                str(Path(fresh) / "trial")]
                        record_command(commands, argv, root, "observe")
                        result = json.loads(capture(argv, root, 300))
                        samples[arm, layout].append(check_observation(result, layout, rows))
                        require((Path(fresh) / "trial.db").stat().st_size == result["main_bytes"],
                                "physical fixture extent changed")
                        print(json.dumps(result | {"arm": arm, "pair": pair + 1, "position": position},
                                         sort_keys=True, allow_nan=False), file=raw, flush=True)
                        accepted += 1
            summarize(writer, samples, rows)
            summary.flush()
        require(all(sha(binaries[arm]) == environment["probes"][arm]["sha256"] for arm in binaries),
                "probe executable changed during measurement")
    require({arm: verify_release(sources[arm], builds[arm], paired, arm) for arm in sources} == attestations,
            "paired source/archive identity changed during measurement")
    require(initial_hashes == {"source": sha(probe), "runner": sha(Path(__file__)),
                               "configuration": sha(root / ".clang-format")}, "probe inputs changed")
    require(accepted == len(SIZES) * PAIRS * len(ARMS), "incomplete rank owner campaign")
    (output / "outcome.json").write_text(json.dumps({"accepted": accepted,
                                                       "verified_rank_queries": accepted * (2 + REPEATS)},
                                                      indent=2) + "\n")
    print(f"Accepted {accepted} trials and {accepted * (2 + REPEATS)} exact rank queries", flush=True)


if __name__ == "__main__":
    main()
