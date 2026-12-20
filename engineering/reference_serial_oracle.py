# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Independent observation-shape and row-count oracle for extended serial workloads."""


def expected_serial_rows(rows, operations, workload):
    """Return the exact checked-row population predicted by the admitted fixture."""
    if workload == "crud":
        expected = {}
        for name, count in (("single", operations), ("batch", min(rows, 32) * operations)):
            for change in ("insert", "update", "delete"):
                base = f"{name}_{change}"
                for suffix in ("", "_execute", "_commit_checkpoint"):
                    expected[base + suffix] = count
        return expected

    # The selected key varies by a fixed stride and an admitted initial extent.
    # Compute the clipped interval and the size of its first key's residue class
    # directly from the independent runner coordinates.
    first_keys = [1 + (index * 997 + rows // 2) % rows for index in range(operations)]
    range_rows = sum(min(32, rows + 1 - key) for key in first_keys)
    if workload == "analytic":
        return {
            "full_scan": rows * operations,
            "non_indexed_order": rows * operations,
            "grouped_join": 8 * operations,
            "three_table_join": range_rows,
            "window_rank": min(128, rows) * operations,
        }
    if workload == "text":
        like_rows = sum(1 + (rows - (key % 8 or 8)) // 8 for key in first_keys)
        return {
            "text_point_hit": operations,
            "text_point_miss": 0,
            "text_range": range_rows,
            "text_non_indexed_equal": operations,
            "text_non_indexed_like": like_rows,
            "text_update": operations,
            "text_update_execute": operations,
            "text_update_commit_checkpoint": operations,
        }
    raise ValueError(f"unknown serial workload {workload}")


def validate_serial(oracle, record, rows, operations, workload):
    """Reject incomplete, malformed or inconsistent observations before aggregation."""
    require, number = oracle["require"], oracle["number"]
    require(type(rows) is int and 10 <= rows <= 100_000 and
            type(operations) is int and 1 <= operations <= 512,
            "unadmitted serial oracle coordinates")
    require(record.get("status") == "ok" and record.get("oracle") == "verified" and
            record.get("workload") == workload, "serial workload did not verify its results")
    require(number(record["rows"], "serial rows", 10) == rows and
            number(record["operations"], "serial operation count", 1) == operations,
            "serial observation identity mismatch")
    # A model-derived name and exact row total are required for every measured
    # series, including zero affected/output rows in the miss workload.
    expected = expected_serial_rows(rows, operations, workload)
    samples, checked_rows = record["samples"], record["checked_rows"]
    require(isinstance(samples, dict) and isinstance(checked_rows, dict) and
            set(samples) == set(expected) == set(checked_rows),
            "serial observation has an incomplete or unexpected series inventory")
    for name, count in expected.items():
        values = samples[name]
        require(isinstance(values, list) and len(values) == operations,
                f"serial observation has an incomplete sample population for {name}")
        for value in values:
            require(number(value, f"{name} duration", 1) < 2 ** 63,
                    f"serial sample duration exceeds its native range for {name}")
        require(number(checked_rows[name], f"{name} checked rows") == count,
                f"serial checked-row oracle differs for {name}")
    for name in expected:
        if name + "_execute" in expected:
            # Both measured subintervals are strictly within the durable
            # operation's begin-through-checkpoint timer in the native probe.
            # The preceding loop checks the equal population sizes and types.
            for total, execution, commit in zip(samples[name], samples[name + "_execute"],
                                                 samples[name + "_commit_checkpoint"]):
                require(execution + commit <= total,
                        f"serial durable subinterval exceeds its enclosing operation for {name}")
    setup = number(record["setup_ns"], "serial setup duration", 1)
    phases = sum(number(record[name], name, 1) for name in
                 ("setup_open_ns", "setup_load_ns", "setup_commit_ns"))
    consolidation = number(record["consolidate_ns"], "serial consolidation duration")
    require(phases + consolidation <= setup < 2 ** 63, "serial setup subinterval exceeds enclosing setup")
    require((record.get("engine") == "consolidated") == (consolidation > 0),
            "serial consolidation boundary differs from the engine profile")
    number(record["main_bytes"], "serial main file length", 1)
    require(number(record["wal_bytes"], "serial terminal WAL bytes") == 0,
            "serial workload did not retire the WAL")
    if record.get("engine") == "reference":
        settings = record["reference_settings"]
        require(isinstance(settings, dict) and settings.get("journal_mode") == "wal" and
                all(type(settings.get(name)) is int and settings[name] == value for name, value in
                    (("synchronous", 2), ("fullfsync", 1), ("checkpoint_fullfsync", 1),
                     ("wal_autocheckpoint", 0))) and
                number(settings["variable_limit"], "reference bind limit", 960) >= 960 and
                isinstance(record.get("reference_version"), str) and record["reference_version"],
                "serial reference durability settings differ from the admitted profile")
