#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Validate automatic and explicit COW protocol and native transfer requests outside timing."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile

PAGE_BYTES = 16_384
FRAME_BYTES = PAGE_BYTES + 24
METADATA_BYTES = 160
PROFILES = ((100_000, 30), (400_000, 30), (1_000_000, 30))
MODES = ("default", "ordinary", "cow")


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def digest(path):
    result = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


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
    exact = bytearray(data)
    exact[offset:offset + 4] = bytes(4)
    require(crc32c(exact) == u32(data, offset), "independent CRC32C differs")


def read_anchor(file, slot):
    file.seek(slot * PAGE_BYTES)
    image = file.read(PAGE_BYTES)
    require(len(image) == PAGE_BYTES and image[:8] == b"GLIFR003" and u32(image, 8) == 3 and
            u32(image, 12) == PAGE_BYTES and image[68] == 1, "anchor mode or geometry differs")
    check_crc(image, 64)
    generation, high_water = u64(image, 16), u64(image, 24)
    root, birth = u64(image, 48), u64(image, 56)
    require(generation > 0 and 0 < root <= high_water and birth == generation and slot == birth % 2,
            "anchor parity or qualified root differs")
    return {"generation": generation, "high_water": high_water, "root": root,
            "identity": image[32:48].hex(), "mode": image[68]}


def read_root(file, anchor):
    file.seek((anchor["root"] + 1) * PAGE_BYTES)
    image = file.read(PAGE_BYTES)
    require(len(image) == PAGE_BYTES and image[:4] == b"GSP3" and u16(image, 4) == 1 and
            u64(image, 8) == anchor["root"] and u64(image, 16) == anchor["generation"] and
            image[24:40].hex() == anchor["identity"], "RootSet qualified owner differs")
    check_crc(image, 44)
    body = image[64:64 + u32(image, 40)]
    require(len(body) in (72, 104) and u64(body, 0) == anchor["generation"] and
            u64(body, 8) == anchor["high_water"] and body[32:64] == bytes(32) and
            u16(body, 64) == 0 and body[66] == 1, "empty allocation authority differs")
    return body


def inspect_file(path, main_bytes):
    require(path.stat().st_size == main_bytes and Path(str(path) + ".wal").stat().st_size == 0,
            "reopened extent or retired WAL differs")
    with path.open("rb") as file:
        base, target = sorted((read_anchor(file, 0), read_anchor(file, 1)), key=lambda a: a["generation"])
        require((base["generation"], target["generation"]) == (1, 2) and
                base["identity"] == target["identity"] and target["root"] == target["high_water"] and
                (target["high_water"] + 2) * PAGE_BYTES == main_bytes,
                "exact CREATE predecessor and fresh final root required")
        read_root(file, base)
        body = read_root(file, target)
        require(len(body) == 104 and u64(body, 72) == base["root"] and u64(body, 80) == base["generation"] and
                u64(body, 88) == base["high_water"] and body[96] == base["mode"],
                "target RootSet does not bind its exact predecessor")
        for page_id in range(1, target["high_water"] + 1):
            file.seek((page_id + 1) * PAGE_BYTES)
            head = file.read(64)
            require(len(head) == 64 and head[:4] == b"GSP3" and u64(head, 8) == page_id and
                    head[24:40].hex() == target["identity"], "stored qualified page header differs")
            birth, kind = u64(head, 16), u16(head, 4)
            if page_id <= base["high_water"]:
                require(0 < birth <= base["generation"], "an old page address was overwritten")
            else:
                require(birth == target["generation"] and kind != 2 and
                        (kind == 1) == (page_id == target["root"]) and u32(head, 40) <= PAGE_BYTES - 64,
                        "fresh contiguous extent differs")
    return {"base": base, "target": target, "fresh_frames": target["high_water"] - base["high_water"],
            "empty_credit_sets": True, "old_births_preserved": True, "root_is_final": True,
            "alternating_anchors": True, "retired_wal": True}


def validate(record):
    mode, rows, columns = record["mode"], record["rows"], record["columns"]
    require(mode in MODES and (rows, columns) in PROFILES and record["oracle"] == "all-cells-verified",
            "profile or exact result oracle differs")
    geometry = record["geometry"]
    base, target, frames = geometry["base"], geometry["target"], geometry["fresh_frames"]
    require(frames == target["high_water"] - base["high_water"] > 0 and
            all(geometry[field] is True for field in ("empty_credit_sets", "old_births_preserved",
                                                       "root_is_final", "alternating_anchors", "retired_wal")),
            "fresh-only authority differs")
    header, footer = bytes.fromhex(record["header_hex"]), bytes.fromhex(record["footer_hex"])
    require(len(header) == 128 and header[:8] == b"GLIFW003" and len(footer) == 32 and
            footer[:8] == b"GLIFEND3" and u32(header, 8) == 3 and u32(header, 12) == PAGE_BYTES,
            "reached header/footer wire geometry differs")
    check_crc(header, 104)
    check_crc(footer, 28)
    require((u64(header, 16), u64(header, 24), u64(header, 32), u64(header, 40),
             u64(header, 48), u64(header, 56), u64(header, 64), u64(header, 72), u64(header, 80)) ==
            (base["generation"], target["generation"], base["high_water"], target["high_water"],
             base["root"], base["generation"], target["root"], target["generation"], frames) and
            header[88:104].hex() == base["identity"] == target["identity"] and
            (header[108], header[109]) == (base["mode"], target["mode"]) and
            header[120:] == bytes(8) and u64(footer, 8) == target["generation"] and u64(footer, 16) == frames,
            "marker differs from exact reopened predecessor/target geometry")
    compact = u64(header, 112)
    require(header[110] == int(compact != 0), "compact flag differs from extent")
    cow = mode == "cow" or (mode == "default" and record["auto_available"] and frames >= 4096)
    if cow:
        require(header[111] == 3 and compact == 0, "COW profile did not dispatch to metadata-only framing")
        expected = METADATA_BYTES
    else:
        require(header[111] == 0, "ordinary comparator did not dispatch ordinary redo")
        expected = METADATA_BYTES + (compact if compact else frames * FRAME_BYTES)
    require(record["wal_write_bytes"] == record["wal_extent_at_sync"] == expected and
            record["main_write_bytes"] == (frames + 1) * PAGE_BYTES and record["sync_order"] == "WMW" and
            record["private_syncs"] == 0, "native requested byte or ordered synchronization witness differs")
    require(record["main_bytes"] == (target["high_water"] + 2) * PAGE_BYTES, "persisted extent differs")
    for key in ("wal_read_bytes", "private_read_bytes", "main_read_bytes", "private_write_bytes"):
        require(type(record[key]) is int and record[key] >= 0, "invalid requested read or private byte count")
    require(record["wal_read_bytes"] == 0 if cow else record["wal_read_bytes"] >= frames * FRAME_BYTES,
            "staged COW or ordinary redo read requests differ from their actual authority")


def verify(path):
    document = json.loads(path.read_text(encoding="utf-8"))
    records = document["records"]
    modes = MODES if document["source_role"] == "candidate" else ("default",)
    expected = {(mode, rows, columns) for mode in modes for rows, columns in PROFILES}
    require(len(records) == len(expected), "protocol witness population differs")
    require({(r["mode"], r["rows"], r["columns"]) for r in records} == expected,
            "protocol witness profile coverage differs")
    for record in records:
        require(record["auto_available"] is (document["source_role"] == "candidate"), "source role differs")
        validate(record)
    for rows, columns in PROFILES:
        peers = [r for r in records if (r["rows"], r["columns"]) == (rows, columns)]
        require(all(r["main_bytes"] == peers[0]["main_bytes"] and r["main_write_bytes"] == peers[0]["main_write_bytes"] for r in peers),
                "comparator and COW did not install equal main geometry")
    print(f"{len(records)} actual requested-write and synchronization profiles independently validated")


def run(args):
    require(not args.output.exists(), "witness output must be new")
    binary = args.binary.resolve(strict=True)
    identities = {"binary": {"path": str(binary), "sha256": digest(binary)}}
    for label, file in (("source", Path(__file__).with_name("bulk-native-probe.cpp")),
                        ("validator", Path(__file__)), ("fault_engine", args.engine),
                        ("grammar", args.grammar), ("foundation", args.foundation)):
        identities[label] = {"path": str(file.resolve(strict=True)), "sha256": digest(file)}
    records = []
    modes = MODES if args.source_role == "candidate" else ("default",)
    for rows, columns in PROFILES:
        for mode in modes:
            with tempfile.TemporaryDirectory(prefix="cow-protocol-", dir=args.scratch) as root:
                database = Path(root) / "db.gsdb"
                command = [str(binary), mode, str(rows), str(columns), str(database)]
                result = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
                require(not result.stderr.strip(), "unexpected native protocol probe diagnostic")
                record = json.loads(result.stdout)
                record["command"] = command
                record["geometry"] = inspect_file(database, record["main_bytes"])
                validate(record)
                records.append(record)
                print(f"{rows} x {columns}, {mode}: {record['wal_write_bytes']} WAL write bytes, "
                      f"{record['wal_read_bytes']} WAL read bytes, {record['main_write_bytes']} main write bytes, "
                      f"{record['sync_order']}", flush=True)
    for identity in identities.values():
        require(digest(identity["path"]) == identity["sha256"], "native witness identity changed during run")
    args.output.write_text(json.dumps({"schema": 1, "architecture": "arm64", "identities": identities,
                                      "source_role": args.source_role, "records": records}, indent=2) + "\n", encoding="utf-8")
    verify(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    execute = sub.add_parser("run")
    for name in ("binary", "engine", "grammar", "foundation", "scratch", "output"):
        execute.add_argument("--" + name, type=Path, required=True)
    execute.add_argument("--source-role", choices=("prior", "candidate"), required=True)
    check = sub.add_parser("verify")
    check.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.action == "run":
        run(args)
    else:
        verify(args.output)


if __name__ == "__main__":
    main()
