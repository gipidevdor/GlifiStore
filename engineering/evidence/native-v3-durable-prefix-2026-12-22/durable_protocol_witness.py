#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Check actual bulk dispatch and ordered full-sync events without accepting timing samples."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile

PAGE_BYTES = 16_384
FRAME_BYTES = PAGE_BYTES + 24
RECORD_OVERHEAD = 160
INTENT_METADATA_BYTES = 208
INTENT_THRESHOLD = 4096
PROFILES = (
    ("bulk-intent", 128, 3, "fallback"),
    ("bulk-intent", 100_000, 30, "fallback"),
    ("bulk-ordinary", 1_000_000, 30, "ordinary"),
    ("bulk-intent", 1_000_000, 30, "intent"),
)


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def sha(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def u64(data, offset):
    return struct.unpack_from("<Q", data, offset)[0]


def crc32c(data):
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82F63B78 if crc & 1 else 0)
    return crc ^ 0xFFFFFFFF


def check_crc(data, offset):
    expected = u32(data, offset)
    zeroed = bytearray(data)
    zeroed[offset:offset + 4] = bytes(4)
    require(crc32c(zeroed) == expected, "anchor or RootSet checksum differs")


def read_anchor(file, slot):
    file.seek(slot * PAGE_BYTES)
    page = file.read(PAGE_BYTES)
    require(len(page) == PAGE_BYTES and page[:8] == b"GLIFR003" and
            u32(page, 8) == 3 and u32(page, 12) == PAGE_BYTES,
            "anchor geometry differs")
    check_crc(page, 64)
    generation, high_water = u64(page, 16), u64(page, 24)
    root, birth = u64(page, 48), u64(page, 56)
    require(generation > 0 and 0 < root <= high_water and birth == generation and
            page[68] == 1 and slot == generation % 2, "anchor identity or parity differs")
    return {"generation": generation, "high_water": high_water, "root": root,
            "identity": page[32:48], "mode": page[68]}


def read_rootset(file, anchor):
    file.seek((anchor["root"] + 1) * PAGE_BYTES)
    page = file.read(PAGE_BYTES)
    require(len(page) == PAGE_BYTES and page[:4] == b"GSP3" and u16(page, 4) == 1 and
            u64(page, 8) == anchor["root"] and u64(page, 16) == anchor["generation"] and
            page[24:40] == anchor["identity"], "RootSet qualified owner differs")
    check_crc(page, 44)
    body = page[64:64 + u32(page, 40)]
    require(len(body) in (72, 104) and u64(body, 0) == anchor["generation"] and
            u64(body, 8) == anchor["high_water"] and body[32:64] == bytes(32) and
            u16(body, 64) == 0 and body[66] == anchor["mode"], "RootSet authority differs")
    return body


def inspect_geometry(path, main_bytes):
    require(path.stat().st_size == main_bytes and Path(str(path) + ".wal").stat().st_size == 0,
            "the independent measured main extent or retired WAL differs")
    with path.open("rb") as file:
        base, target = sorted((read_anchor(file, 0), read_anchor(file, 1)),
                              key=lambda anchor: anchor["generation"])
        require((base["generation"], target["generation"]) == (1, 2) and
                base["identity"] == target["identity"] and target["root"] == target["high_water"] and
                (target["high_water"] + 2) * PAGE_BYTES == main_bytes,
                "fresh-tail probe did not retain the exact CREATE predecessor and final root")
        read_rootset(file, base)
        target_body = read_rootset(file, target)
        require(len(target_body) == 104 and u64(target_body, 72) == base["root"] and
                u64(target_body, 80) == base["generation"] and
                u64(target_body, 88) == base["high_water"] and target_body[96] == base["mode"],
                "the complete target does not bind the exact predecessor")
        payload_bytes = 0
        for page_id in range(1, target["high_water"] + 1):
            file.seek((page_id + 1) * PAGE_BYTES)
            header = file.read(64)
            require(len(header) == 64 and header[:4] == b"GSP3" and
                    u64(header, 8) == page_id and header[24:40] == target["identity"],
                    "qualified page header differs")
            kind, birth, payload = u16(header, 4), u64(header, 16), u32(header, 40)
            if page_id <= base["high_water"]:
                require(0 < birth <= base["generation"], "an old page address was overwritten")
            else:
                require(birth == target["generation"] and kind != 2 and
                        (kind == 1) == (page_id == target["root"]) and payload <= PAGE_BYTES - 64,
                        "the new extent is not an exact qualified data tail")
                payload_bytes += payload
        frames = target["high_water"] - base["high_water"]
    return {"base_high_water": base["high_water"], "target_high_water": target["high_water"],
            "fresh_frames": frames, "fresh_payload_bytes": payload_bytes, "root_is_final": True,
            "empty_credit_sets": True, "old_births_preserved": True, "alternating_anchors": True}


def validate(record):
    mode, rows, columns, layout = record["profile"]
    require((mode, rows, columns, layout) in PROFILES and
            record["oracle"] == "all-cells-verified" and record["wal_before_checkpoint_bytes"] == 0,
            "protocol witness identity or oracle differs")
    geometry = record["geometry"]
    frames = geometry["fresh_frames"]
    require(type(frames) is int and frames > 0 and
            geometry["target_high_water"] - geometry["base_high_water"] == frames and
            record["main_bytes"] == (geometry["target_high_water"] + 2) * PAGE_BYTES and
            0 <= geometry["fresh_payload_bytes"] <= frames * (PAGE_BYTES - 64) and
            all(geometry[field] is True for field in ("root_is_final", "empty_credit_sets",
                "old_births_preserved", "alternating_anchors")), "fresh-tail geometry differs")
    require((frames >= INTENT_THRESHOLD) == (layout != "fallback"), "dispatch threshold differs")
    witness = record["protocol_witness"]
    for field in ("wal_write_bytes", "main_write_bytes", "private_write_bytes",
                  "wal_syncs", "main_syncs", "private_syncs"):
        require(type(witness[field]) is int and witness[field] >= 0, "native event count differs")
    require(witness["sync_order_overflow"] is False and witness["private_syncs"] == 0 and
            witness["main_write_bytes"] == (frames + 1) * PAGE_BYTES,
            "main page or private staging boundary differs")
    if layout == "intent":
        require(witness["wal_write_bytes"] == INTENT_METADATA_BYTES and witness["wal_syncs"] == 3 and
                witness["main_syncs"] == 2 and witness["sync_order"] == "WMWMW",
                "the large arm did not execute the separately sealed tail intent")
    else:
        full = RECORD_OVERHEAD + frames * FRAME_BYTES
        compact = RECORD_OVERHEAD + 88 * frames + geometry["fresh_payload_bytes"]
        # The small controls use a resident owner; only an eligible compact form can reduce its WAL.
        expected = compact if 2 <= frames <= 32 and full - compact >= PAGE_BYTES else full
        require(witness["wal_write_bytes"] == expected and witness["wal_syncs"] == 2 and
                witness["main_syncs"] == 1 and witness["sync_order"] == "WMW",
                "ordinary control used a different redo or synchronization boundary")
    if frames > 256:
        require(witness["private_write_bytes"] > 0, "large probe omitted the staged private owner")


def verify(path):
    evidence = json.loads(path.read_text(encoding="utf-8"))
    require(evidence["schema"] == 1 and evidence["architecture"] == "arm64", "witness schema differs")
    records = evidence["records"]
    require([tuple(record["profile"]) for record in records] == list(PROFILES), "witness population differs")
    for record in records:
        validate(record)
    print(f"{len(records)} actual bulk dispatch and ordered full-sync witnesses validated")


def run(args):
    require(not args.output.exists(), "witness output must be new")
    probe = Path(__file__).with_name("durable_probe.cpp")
    sources = {"probe": probe, "validator": Path(__file__),
               "binary": args.binary, "fault_engine": args.engine,
               "grammar": args.grammar, "foundation": args.foundation}
    identities = {name: {"path": str(path), "sha256": sha(path)} for name, path in sources.items()}
    arch = subprocess.check_output(["lipo", "-archs", str(args.binary)], text=True).strip()
    require(arch == "arm64", "non-native fault probe")
    records = []
    for mode, rows, columns, layout in PROFILES:
        with tempfile.TemporaryDirectory(prefix="bulk-protocol-witness-", dir=args.scratch) as root:
            path = Path(root) / "db"
            command = [str(args.binary), mode, str(rows), str(columns), str(path)]
            result = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
            require(not result.stderr.strip(), "unexpected fault-probe diagnostic")
            raw = json.loads(result.stdout)
            require((raw["mode"], raw["rows"], raw["columns"]) == (mode, rows, columns),
                    "fault probe identity differs")
            record = {"profile": (mode, rows, columns, layout), "command": command,
                      "oracle": raw["oracle"], "main_bytes": raw["main_bytes"],
                      "wal_before_checkpoint_bytes": raw["wal_before_checkpoint_bytes"],
                      "geometry": inspect_geometry(path, raw["main_bytes"]),
                      "protocol_witness": raw["protocol_witness"]}
            validate(record)
            records.append(record)
            print(f"{rows} x {columns}, {layout}, {record['protocol_witness']}", flush=True)
    require(all(sha(path) == identities[name]["sha256"] for name, path in sources.items()),
            "protocol source or linked library identity changed during the witness")
    args.output.write_text(json.dumps({"schema": 1, "architecture": arch, "identities": identities,
                                       "records": records}, indent=2) + "\n", encoding="utf-8")
    verify(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    witness = commands.add_parser("run")
    for name in ("binary", "engine", "grammar", "foundation", "scratch", "output"):
        witness.add_argument("--" + name, type=Path, required=True)
    check = commands.add_parser("verify")
    check.add_argument("path", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        run(args)
    else:
        verify(args.path)


if __name__ == "__main__":
    main()
