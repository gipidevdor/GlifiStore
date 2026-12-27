#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare the ARM64 instruction sequences of the measured SUM paths."""

import argparse
from pathlib import Path
import re
import subprocess


def inspect(binary):
    listing = subprocess.check_output(["nm", "-n", "-C", str(binary)], text=True)
    symbols = re.findall(r"^([0-9a-f]{16}) [tT] (.+)$", listing, re.MULTILINE)
    found = {}
    for index, (address, name) in enumerate(symbols):
        if "sum_native_bigint_matches<std::__1::greater_equal<void>>" not in name:
            continue
        if "visit_native_bigint_matches<" in name:
            kind = "scalar_replay"
        elif "::try_select_batch<" in name and "ParallelExecutor::parallel_for<" in name:
            kind = "parallel_verifier"
        elif "try_select_batch<" not in name and "'lambda'" not in name:
            kind = "sum_helper"
        else:
            continue
        if kind in found:
            raise ValueError(f"{binary} has multiple symbols for {kind}")
        end = next(other for other, _ in symbols[index + 1:] if other != address)
        assembly = subprocess.check_output(
            ["xcrun", "llvm-objdump", "--disassemble", f"--start-address=0x{address}",
             f"--stop-address=0x{end}", str(binary)], text=True)
        rows = re.findall(r"^[0-9a-f]+:\s+([0-9a-f]{8})\s+(\S+)", assembly, re.MULTILINE)
        if not rows:
            raise ValueError(f"{binary} has an empty instruction sequence for {kind}")
        found[kind] = int(address, 16) % 64, rows
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("revised", type=Path)
    args = parser.parse_args()
    prior = inspect(args.prior)
    revised = inspect(args.revised)
    for kind in ("parallel_verifier", "scalar_replay", "sum_helper"):
        before_alignment, before = prior[kind]
        after_alignment, after = revised[kind]
        if [mnemonic for _, mnemonic in before] != [mnemonic for _, mnemonic in after]:
            raise ValueError(f"the instruction mnemonics differ for {kind}")
        changed = sorted({mnemonic for (original, mnemonic), (updated, _) in zip(before, after)
                          if original != updated})
        print(f"{kind} instructions={len(before)} entry_mod_64={before_alignment},{after_alignment} "
              f"mnemonics_with_encoding_changes={','.join(changed)}")


if __name__ == "__main__":
    main()
