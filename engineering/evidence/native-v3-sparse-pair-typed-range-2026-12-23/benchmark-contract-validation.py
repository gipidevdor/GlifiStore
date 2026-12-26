#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Check legacy and explicit checkpoint contracts without accepting synthetic timings."""

import copy
import gzip
import json
from pathlib import Path
import runpy
import sys
import tempfile

sys.dont_write_bytecode = True
root = Path.cwd()
sys.path.insert(0, str(root / "engineering"))
import reference_campaign as campaign
import validate_reference_campaign as validation

oracle = runpy.run_path(str(campaign.ORACLE))
legacy = campaign.NATIVE_IMMEDIATE_CHECKPOINT
explicit = campaign.NATIVE_EXPLICIT_CHECKPOINT
prior = Path(__file__).parent / "prior"
assert campaign.native_checkpoint_contract(prior) == legacy
assert campaign.native_checkpoint_contract(root) == explicit
records = {}
raw = root / "engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/paired-raw.jsonl.gz"
with gzip.open(raw, "rt", encoding="utf-8") as source:
    for line in source:
        record = json.loads(line)
        workload = record.get("workload_profile")
        engine = record["engine"]
        if workload in ("read", "mixed", "recovery", "scale") and (
                (record["arm"] == "prior" and engine == "delta") or engine == "reference"):
            records.setdefault((workload, engine), record)
assert len(records) == 8


def coordinates(record, workload):
    if workload == "scale":
        return tuple(str(record[k]) for k in ("rows", "columns"))
    return tuple(str(record[k]) for k in ("rows", "operations_per_client", "participants"))


def both(record, workload, contract):
    engine = record["engine"]
    coords = coordinates(record, workload)
    if workload != "scale":
        campaign.validate_record(oracle, record, engine, workload, coords, root, contract)
    validation.validate_record(oracle, record, workload, coords, engine, contract)


def rejected_both(record, workload, contract):
    engine = record["engine"]
    coords = coordinates(record, workload)
    checks = (lambda: campaign.validate_record(oracle, record, engine, workload, coords, root, contract),
              lambda: validation.validate_record(oracle, record, workload, coords, engine, contract))
    for check in checks:
        try:
            check()
        except ValueError:
            continue
        raise AssertionError(f"incorrect contract accepted in {workload}")


for (workload, engine), record in records.items():
    both(record, workload, legacy)
    if engine == "reference" or workload == "scale":
        both(record, workload, explicit)
        continue
    candidate = copy.deepcopy(record)
    candidate["native_checkpoint_contract"] = explicit
    if workload == "recovery":
        candidate["wal_before_reopen_bytes"] = 16 * 1024
    else:
        candidate["checkpoint_ns"] = 1
    both(candidate, workload, explicit)
    rejected_both(record, workload, explicit)
    rejected_both(candidate, workload, legacy)
    if workload == "recovery":
        for wal in (0, 1, campaign.MIB + 16 * 1024):
            rejected_both(candidate | {"wal_before_reopen_bytes": wal}, workload, explicit)
        rejected_both(candidate | {"checkpoint_ns": 1}, workload, explicit)
    else:
        rejected_both(candidate | {"checkpoint_ns": 0}, workload, explicit)
    print(f"legacy exact {workload} and synthetic versioned {workload} accepted; incorrect contract rejected")

with tempfile.TemporaryDirectory(prefix="checkpoint-version-", dir=Path(__file__).parent) as scratch:
    marker = Path(scratch) / "benchmarks/reference_concurrency.cpp"
    marker.parent.mkdir()
    marker.write_text('constexpr std::string_view kNativeCheckpointContract = "unknown";\n', encoding="utf-8")
    try:
        campaign.native_checkpoint_contract(Path(scratch))
    except ValueError:
        pass
    else:
        raise AssertionError("unknown source checkpoint declaration accepted")

print("PASS: exact historical scale/concurrent records, explicit versioned controls, wrong version/phase/WAL rejection; no timing evidence retained.")
