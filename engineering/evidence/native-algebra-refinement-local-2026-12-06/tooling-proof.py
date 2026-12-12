#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Exercise the native qualification gates without building or timing anything."""

import copy
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch


READ = ("reads", "file", "single")
RSS = ("rss", "mixed", "page_bigint_null")
PAIRS = 7
MAGNITUDE = 10 ** 17


def rejects(label, action, problem):
    try:
        action()
    except ValueError as error:
        assert problem in str(error), f"{label} failed for the wrong reason: {error}"
        print(f"PASS {label}")
    else:
        raise AssertionError(f"{label} did not reject")


def records(tool, job, delta=0):
    """Emit complete tiny traces at the policy limit plus an optional unit."""
    target = "point_hit" if job == READ else "peak_rss_bytes"
    numerator = 110 if job == READ else 101
    for pair in range(1, PAIRS + 1):
        order = tool["ARM_NAMES"] if pair % 2 else tool["ARM_NAMES"][::-1]
        for arm in order:
            metrics = {name: MAGNITUDE for name in tool["metrics_for"](job)}
            if job == RSS:
                metrics.update(base_rows=32768, delta_rows=17, result_rows=64)
            if arm == "current":
                metrics[target] = MAGNITUDE * numerator // 100 + delta
            yield {
                "phase": job[0], "mode": job[1], "workload": job[2], "pair": pair,
                "arm": arm, "order": order, "observation": metrics,
            }


def write_trace(path, rows):
    path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")


def prove_order(tool, work):
    trace = work / "trace.jsonl"
    rows = list(records(tool, READ))
    write_trace(trace, rows)
    read = lambda: tool["paired_ratios"](trace, [READ], PAIRS)
    assert read()[(*READ, "point_hit")] == [Fraction(11, 10)] * PAIRS

    invalid_metric = copy.deepcopy(rows)
    invalid_metric[1]["observation"]["point_hit"] = False
    invalid_pair = copy.deepcopy(rows)
    invalid_pair[0]["pair"] = True
    transforms = (
        ("missing arm", rows[:-1], "missing"),
        ("duplicate arm", rows[:1] + rows, "wrong"),
        ("reversed pair order", rows[1::-1] + rows[2:], "wrong"),
        ("additional observation", rows + rows[-1:], "additional"),
        ("Boolean metric", invalid_metric, "invalid"),
        ("Boolean pair number", invalid_pair, "wrong"),
    )
    for label, rejected, diagnostic in transforms:
        write_trace(trace, rejected)
        rejects(label, read, diagnostic)
    print("PASS exact trace pairs and arm order")


def prove_identity(tool, contract, work):
    revision = contract["baseline_revision"]
    profile = contract["release"]
    native = contract["host"]
    build = work / "profile"
    binary = work / "reads"
    prefix = "-DGLIFISTORE_SQLCMP_"
    archive_args = [str(build / archive) for archive in tool["ARCHIVES"]]
    definitions = {
        "REVISION": f'"{revision}"', "CONFIG": '"Release"', "DIRTY": '"false"',
        "SYSTEM": '"Darwin"', "PROCESSOR": json.dumps(native["architecture"]),
        "COMPILER": json.dumps(profile["compiler"]),
        "FLAGS_HEX": json.dumps(profile["global_cxx_flags"].encode().hex()),
        "CONFIG_FLAGS_HEX": json.dumps(profile["configuration_cxx_flags"].encode().hex()),
        "ASAN": "0", "TSAN": "0", "COVERAGE": "0", "FUZZING": "0",
    }
    command = ["/usr/bin/c++", *(f"{prefix}{key}={value}" for key, value in definitions.items()),
               *archive_args, "-o", str(binary)]
    check = lambda args: tool["check_link_command"](args, binary, build, revision, contract)
    check(command)
    wrong_revision = [arg.replace(revision, "0" * 40) for arg in command]
    instrumented = [arg.replace(f"{prefix}ASAN=0", f"{prefix}ASAN=1") for arg in command]
    mixed_archives = [arg.replace(str(build), str(work / "different-profile")) for arg in command]
    wrong_output = command[:-1] + [str(work / "prebuilt")]
    for label, rejected, diagnostic in (
        ("wrong source revision", wrong_revision, "revision"),
        ("instrumented Release command", instrumented, "asan"),
        ("mixed arm archives", mixed_archives, "unexpected link inputs"),
        ("stale executable output", wrong_output, "unexpected link inputs"),
        ("repeated revision definition", command + [f'{prefix}REVISION="{revision}"'], "revision"),
    ):
        rejects(label, lambda: check(rejected), diagnostic)

    wrong_digest = copy.deepcopy(contract)
    wrong_digest["inputs_sha256"]["collector"] = "0" * 64
    rejects("modified collector digest",
            lambda: tool["read_contract"](json.dumps(wrong_digest).encode(), native), "pinned input differs")
    rejects("incompatible host", lambda: tool["read_contract"](json.dumps(contract).encode(), {}),
            "host differs")
    print("PASS pinned Release link provenance and input digests")


def prove_limits(tool, contract, work):
    contract = copy.deepcopy(contract)
    contract.pop("controls", None)
    contract["cases"] = [
        dict(zip(tool["KEY_FIELDS"], (*READ, "point_hit")), pairs=PAIRS),
        dict(zip(tool["KEY_FIELDS"], (*RSS, "peak_rss_bytes")), pairs=PAIRS),
    ]
    planned, cohorts = tool["case_plan"](contract, [READ, RSS])
    duplicated = dict(contract, cases=contract["cases"] * 2)
    rejects("duplicate protected case", lambda: tool["case_plan"](duplicated, [READ, RSS]),
            "duplicate protected case")
    raw = json.dumps(contract).encode()
    revision = contract["baseline_revision"]
    roles = {arm: revision for arm in tool["ARM_NAMES"]}

    def fake_link_probes(build, source, requested, root, role, sources, output, jobs, config):
        binary = root / role / "reads"
        binary.parent.mkdir()
        binary.write_bytes(role.encode())
        return {"probes": {"reads": {"sha256": hashlib.sha256(role.encode()).hexdigest()}}}

    measure = tool["measure"]
    for delta, expected in ((0, "pass"), (1, "regression")):
        sink = work / f"decision-{delta}"
        sink.mkdir()

        def run_phase(_root, jobs, _fixture, destination, pairs):
            assert pairs == PAIRS
            write_trace(destination, [row for job in jobs for row in records(tool, job, delta)])

        staged = SimpleNamespace(run_path=lambda _: {
            "check_run_identity": lambda *_: None,
            "run_phase": run_phase,
            "summarize": lambda *_: None,
        })
        with patch.dict(measure.__globals__, runpy=staged, link_probes=fake_link_probes,
                        clean_source=lambda *_: revision):
            decisions = measure(1, sink, raw, contract, contract["host"], roles, roles, roles, planned, cohorts)
        assert [row["result"] for row in decisions] == [expected, expected], decisions
        for decision in decisions:
            ratio, limit = (Fraction(decision[key]) for key in ("ratio", "limit"))
            assert (ratio == limit if delta == 0 else ratio - limit == Fraction(1, MAGNITUDE))
    print("PASS both exact limits accepted, one additional unit rejected")


def main(argv):
    repo = Path(argv[1]).resolve() if len(argv) == 2 else Path.cwd()
    tool = runpy.run_path(str(repo / "engineering/qualify_native_performance.py"))
    path = repo / "engineering/native-performance-invariants.json"
    contract = json.loads(path.read_text())
    tool["read_contract"](path.read_bytes(), contract["host"])
    collector = runpy.run_path(str(tool["COLLECTOR"]))
    supported = collector["benchmark_jobs"]()
    cases, cohorts = tool["case_plan"](contract, supported)
    assert ("writes", "memory", "composite") in cohorts[21]
    assert ("writes", "memory", "composite", "delete_ns") not in cases
    duplicated = dict(contract, controls=contract["controls"] * 2)
    rejects("duplicate comparison control", lambda: tool["case_plan"](duplicated, supported),
            "duplicate control")
    with tempfile.TemporaryDirectory(prefix="native-qualification-proof-") as directory:
        work = Path(directory)
        prove_order(tool, work)
        prove_identity(tool, contract, work)
        prove_limits(tool, contract, work)


if __name__ == "__main__":
    main(sys.argv)
