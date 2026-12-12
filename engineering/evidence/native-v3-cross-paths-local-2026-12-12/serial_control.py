#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Link the existing scale workload with one native worker."""

import argparse
import json
from pathlib import Path
import shlex
import shutil
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=lambda value: Path(value).resolve())
    parser.add_argument("output", type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    args.output.mkdir()
    commands = subprocess.check_output(
        ["ninja", "-C", str(args.build), "-t", "commands", "glifistore_reference_scale"],
        text=True,
    ).splitlines()
    compile_line = next(line for line in commands if "reference_scale.cpp.o -c" in line)
    link_line = next(line for line in commands if " -o glifistore_reference_scale " in line)
    compile_args = shlex.split(compile_line)
    origin = Path(compile_args[-1])
    source = origin.read_text(encoding="utf-8")
    default = "auto database = Database::open(path);"
    if source.count(default) != 1:
        raise ValueError("the scale workload's native open has changed")
    serial = args.output / origin.name
    serial.write_text(source.replace(default, "auto database = Database::open(path, {.max_workers = 1});"),
                      encoding="utf-8")
    header = origin.with_name("reference_scale_sql.hpp")
    shutil.copyfile(header, args.output / header.name)

    obj = args.output / "serial.o"
    compile_args[compile_args.index("-o") + 1] = str(obj)
    compile_args[compile_args.index("-MF") + 1] = str(obj.with_suffix(".d"))
    compile_args[-1] = str(serial)
    link_args = shlex.split(link_line)[2:-2]
    obj_index = next(index for index, value in enumerate(link_args)
                     if value.endswith("/reference_scale.cpp.o"))
    link_args[obj_index] = str(obj)
    link_args[link_args.index("-o") + 1] = str(args.output / "glifistore_scale_serial")
    subprocess.run(compile_args, cwd=args.build, check=True)
    subprocess.run(link_args, cwd=args.build, check=True)
    (args.output / "commands.json").write_text(json.dumps({"compile": compile_args, "link": link_args}, indent=2)
                                                + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
