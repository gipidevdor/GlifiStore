#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare the effective libc++ inputs to native comparison qualification."""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import shlex
import subprocess


WITNESS = (
    "#include <Availability.h>\n"
    "#include <algorithm>\n"
    "#include <map>\n"
    "#include <ranges>\n"
    "#include <set>\n"
)
COMPARISON_HEADERS = (
    "__algorithm/make_heap.h",
    "__algorithm/partial_sort.h",
    "__algorithm/ranges_sort.h",
    "__algorithm/sift_down.h",
    "__algorithm/sort.h",
    "__algorithm/stable_sort.h",
    "__tree",
    "map",
    "set",
)
MACROS = (
    "_LIBCPP_DEBUG_RANDOMIZE_UNSPECIFIED_STABILITY",
    "_LIBCPP_HARDENING_MODE",
    "_LIBCPP_VERSION",
    "__ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__",
    "__MAC_OS_X_VERSION_MAX_ALLOWED",
    "__aarch64__",
    "__apple_build_version__",
)


def sdk_args(sdk, explicit):
    return ["-isysroot", str(sdk)] if explicit else []


def dependency_hashes(compile_entry, sdk, explicit):
    command = shlex.split(compile_entry["command"])
    output_index = command.index("-o")
    del command[output_index:output_index + 2]
    command.remove("-c")
    command[1:1] = sdk_args(sdk, explicit)
    output = subprocess.check_output(
        command + ["-M", "-MT", "executor"], cwd=compile_entry["directory"], text=True
    )
    prefix = str(sdk / "usr/include/c++/v1") + "/"
    paths = {Path(word) for word in output.replace("\\\n", "").split()
             if word.startswith(prefix)}
    if not paths:
        raise ValueError(f"{sdk} supplied no libc++ dependencies")
    return {str(path).removeprefix(prefix): sha256(path.read_bytes()).hexdigest() for path in paths}


def preprocess(compiler, sdk, explicit, options):
    command = [compiler, *sdk_args(sdk, explicit), "-arch", "arm64", "-std=c++23",
               "-DNDEBUG", "-x", "c++", "-E", *options, "-"]
    return subprocess.check_output(command, input=WITNESS, text=True)


def expanded_hashes(compiler, sdk, explicit):
    prefix = str(sdk / "usr/include/c++/v1") + "/"
    bodies = {name: [] for name in COMPARISON_HEADERS}
    current = ""
    for line in preprocess(compiler, sdk, explicit, []).splitlines():
        if line.startswith("#"):
            marker = re.match(r'^# \d+ "([^"]+)"', line)
            if marker:
                current = marker[1].removeprefix(prefix)
        elif current in bodies and line.strip():
            bodies[current].append(line.strip())
    if not all(bodies.values()):
        raise ValueError(f"{sdk} expanded comparison inputs are incomplete")
    return {name: sha256("\n".join(lines).encode()).hexdigest() for name, lines in bodies.items()}


def effective_macros(compiler, sdk, explicit):
    result = {}
    for line in preprocess(compiler, sdk, explicit, ["-dM"]).splitlines():
        parts = line.split(maxsplit=2)
        if len(parts) >= 2 and parts[0] == "#define":
            result[parts[1]] = parts[2] if len(parts) == 3 else ""
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--old-sdk", required=True, type=Path)
    parser.add_argument("--current-sdk", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    entries = json.loads((args.build / "compile_commands.json").read_text())
    compile_entry = next(
        entry for entry in entries
        if entry["file"].endswith("/execution/executor.cpp") and "fault_engine" not in entry["command"]
    )
    compiler = shlex.split(compile_entry["command"])[0]
    old = args.old_sdk
    current = args.current_sdk
    old_headers = dependency_hashes(compile_entry, old, True)
    new_headers = dependency_hashes(compile_entry, current, False)
    old_bodies = expanded_hashes(compiler, old, True)
    new_bodies = expanded_hashes(compiler, current, False)
    old_macros = effective_macros(compiler, old, True)
    new_macros = effective_macros(compiler, current, False)
    differing_macros = {
        key: [old_macros.get(key), new_macros.get(key)]
        for key in old_macros.keys() | new_macros.keys()
        if key.startswith("_LIBCPP_") and old_macros.get(key) != new_macros.get(key)
    }
    if old_headers != new_headers or old_bodies != new_bodies or differing_macros:
        raise ValueError("the comparison dependency set, fingerprint or compiler configuration differs")
    if (old_macros["__MAC_OS_X_VERSION_MAX_ALLOWED"], new_macros["__MAC_OS_X_VERSION_MAX_ALLOWED"]) != (
        "__MAC_27_2", "__MAC_27_3"
    ):
        raise ValueError("the witness did not exercise both intended SDK bounds")
    result = {
        "compiler": subprocess.check_output([compiler, "--version"], text=True).strip(),
        "executor_compile_command": compile_entry["command"],
        "explicit_sdk_27_2": str(old),
        "default_sdk_27_3": str(current),
        "explicit_sdk_macros": {key: old_macros.get(key) for key in MACROS},
        "default_sdk_macros": {key: new_macros.get(key) for key in MACROS},
        "libcxx_dependencies": old_headers,
        "expanded_comparison_bodies_sha256": old_bodies,
        "changed_libcxx_macros": differing_macros,
    }
    with args.output.open("x", encoding="utf-8") as file:
        json.dump(result, file, indent=2, sort_keys=True)
        print(file=file)
    print(f"{len(old_headers)} dependency hashes and {len(old_bodies)} expanded bodies agree")


if __name__ == "__main__":
    main()
