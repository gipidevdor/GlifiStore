#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Exercise actual final native recovery and scale records without retaining timings."""

import hashlib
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
contract = campaign.native_checkpoint_contract(root)
assert contract == campaign.NATIVE_EXPLICIT_CHECKPOINT
scratch = Path(__file__).parent
build = scratch / "candidate-build"
production_manifest = root / "engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/candidate-source-sha256.txt"
records = []
for workload, coords in (("recovery", ("1000", "1", "1")), ("recovery", ("10000", "1", "1")),
                         ("scale", ("1000", "3"))):
    binary = build / campaign.binary_for(workload)
    checksum = hashlib.sha256(binary.read_bytes()).hexdigest()
    for engine in ("delta", "consolidated"):
        with tempfile.TemporaryDirectory(prefix="benchmark-contract-smoke-", dir=scratch) as name:
            fixture = Path(name)
            argv = campaign.argument_vector(binary, engine, workload, coords, fixture / "trial")
            execution = campaign.native_process(argv, 60)
            assert not execution.stderr.strip(), execution.stderr
            record = validation.checked_json(execution.stdout)
            campaign.validate_record(oracle, record, engine, workload, coords, fixture, contract)
            record["allocated_bytes"] = campaign.allocation(fixture)
            validation.validate_record(oracle, record, workload, coords, engine, contract)
            semantic = {"workload": workload, "engine": engine, "coordinates": list(coords),
                        "argv": argv, "binary_sha256": checksum, "verified": True,
                        "oracle": "live and independent offline exact"}
            if workload == "recovery":
                semantic |= {"contract": record["native_checkpoint_contract"],
                             "retained_wal_before_reopen_bytes": record["wal_before_reopen_bytes"],
                             "wal_after_reopen_bytes": record["wal_bytes"],
                             "separate_checkpoint_absent": record["checkpoint_ns"] == 0}
            else:
                semantic |= {"committed_rows": record["committed_rows"],
                             "native_commit_boundary_present": record["phases"]["commit"] is not None,
                             "separate_checkpoint_absent": record["phases"]["checkpoint"] is None,
                             "wal_retired_bytes": record["wal_bytes"]}
            records.append(semantic)
            print(f"PASS {workload} {engine} {'x'.join(coords)}", flush=True)
output = {"source_manifest_sha256": hashlib.sha256(production_manifest.read_bytes()).hexdigest(),
          "native_contract": contract, "observations": records,
          "scope": "Correctness only; timings and process metrics discarded."}
(scratch / "benchmark-contract-native-smoke.json").write_text(json.dumps(output, indent=2) + "\n")
print("PASS: native checkpoint contract, complete recovery oracle, native scale combined boundary; no timing evidence retained.")
