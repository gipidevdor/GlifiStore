#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Run the retained paired JOIN driver against the operand ownership fixtures."""

import runpy
import sys


CASES = {
    "count": (65_536, 65_536, 65_536, 4),
    "small": (32, 32, 32, 4),
    "derived-short": (16, 16, 16, 1),
    "derived-blocks": (2_048, 2_048, 2_048, 1),
    "lateral": (256, 256, 256, 1),
}


def main():
    if len(sys.argv) < 2:
        raise SystemExit("expected retained driver, prior probe, candidate probe, and output directory")
    driver = runpy.run_path(sys.argv.pop(1))
    driver["CASES"].clear()
    driver["CASES"].update(CASES)
    driver["main"]()


if __name__ == "__main__":
    main()
