#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Compare current Release libc++ reachability and expansion against retained prior evidence."""

import argparse
from hashlib import sha256
import importlib.util
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys


def load_helper(source):
    spec = importlib.util.spec_from_file_location("comparison_audit", source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def compile_arguments(command):
    arguments = shlex.split(command)
    output = arguments.index("-o")
    del arguments[output:output + 2]
    arguments.remove("-c")
    if not arguments[-1].endswith("/execution/executor.cpp"):
        raise ValueError("unexpected executor compile command")
    return arguments[:-1]


def comparison_flags(command):
    return [flag for flag in compile_arguments(command)[1:] if not flag.startswith("-I")]


def invoke_witness(arguments, witness, options):
    return subprocess.check_output(
        [*arguments, "-x", "c++", "-E", *options, "-"],
        input=witness,
        text=True,
    )


def parse_macros(output):
    macros = {}
    for line in output.splitlines():
        parts = line.split(maxsplit=2)
        if len(parts) >= 2 and parts[0] == "#define":
            macros[parts[1]] = parts[2] if len(parts) == 3 else ""
    return macros


def body_hashes(output, sdk, names):
    prefix = str(sdk / "usr/include/c++/v1") + "/"
    bodies = {name: [] for name in names}
    current = ""
    for line in output.splitlines():
        if line.startswith("#"):
            marker = re.match(r'^# \d+ "([^"]+)"', line)
            if marker:
                current = marker[1].removeprefix(prefix)
        elif current in bodies and line.strip():
            bodies[current].append(line.strip())
    if not all(bodies.values()):
        raise ValueError("Release witness did not reach all comparison headers")
    return {name: sha256("\n".join(lines).encode()).hexdigest() for name, lines in bodies.items()}


def differences(prior, current):
    return {
        key: [prior.get(key), current.get(key)]
        for key in prior.keys() | current.keys()
        if prior.get(key) != current.get(key)
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--retained", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--sdk", type=Path, default=Path("/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"))
    arguments = parser.parse_args()
    retained = json.loads(arguments.retained.read_text())
    helper = load_helper(arguments.retained.with_name("audit-comparison-headers.py"))
    entries = json.loads((arguments.build / "compile_commands.json").read_text())
    entry = next(
        item for item in entries
        if item["file"].endswith("/execution/executor.cpp") and "fault_engine" not in item["command"]
    )
    compiler_arguments = compile_arguments(entry["command"])
    compiler = compiler_arguments[0]
    sdk = arguments.sdk
    current_headers = helper.dependency_hashes(entry, sdk, False)
    witness_bodies = helper.expanded_hashes(compiler, sdk, False)
    witness_macros = helper.effective_macros(compiler, sdk, False)
    release_bodies = body_hashes(
        invoke_witness(compiler_arguments, helper.WITNESS, []), sdk, helper.COMPARISON_HEADERS
    )
    release_macros = parse_macros(invoke_witness(compiler_arguments, helper.WITNESS, ["-dM"]))
    executor_macros = parse_macros(subprocess.check_output(
        [*compiler_arguments, "-E", "-dM", entry["file"]],
        cwd=entry["directory"],
        text=True,
    ))
    retained_macros = retained["default_sdk_macros"]
    selected = {name: witness_macros.get(name) for name in helper.MACROS}
    release_selected = {name: release_macros.get(name) for name in helper.MACROS}
    executor_selected = {name: executor_macros.get(name) for name in helper.MACROS}
    expected = dict(retained_macros, __apple_build_version__="21000503")
    old_flags = comparison_flags(retained["executor_compile_command"])
    new_flags = comparison_flags(entry["command"])
    header_diff = differences(retained["libcxx_dependencies"], current_headers)
    body_diff = differences(retained["expanded_comparison_bodies_sha256"], witness_bodies)
    release_body_diff = differences(retained["expanded_comparison_bodies_sha256"], release_bodies)
    release_libcxx_macro_diff = differences(
        {name: value for name, value in witness_macros.items() if name.startswith("_LIBCPP_")},
        {name: value for name, value in release_macros.items() if name.startswith("_LIBCPP_")},
    )
    accepted = (
        len(retained["libcxx_dependencies"]) == len(current_headers) == 903
        and len(witness_bodies) == len(release_bodies) == 9
        and not header_diff
        and not body_diff
        and not release_body_diff
        and not release_libcxx_macro_diff
        and selected == release_selected == executor_selected == expected
        and old_flags == new_flags
    )
    report = {
        "compiler": subprocess.check_output([compiler, "--version"], text=True).strip(),
        "executor_compile_command": entry["command"],
        "default_sdk_27_3": str(sdk),
        "retained_evidence_sha256": sha256(arguments.retained.read_bytes()).hexdigest(),
        "retained_default_sdk_macros": retained_macros,
        "default_sdk_macros": selected,
        "actual_release_witness_macros": release_selected,
        "actual_release_executor_macros": executor_selected,
        "changed_retained_selected_macros": differences(retained_macros, selected),
        "actual_release_witness_libcxx_macros": {
            name: value for name, value in release_macros.items() if name.startswith("_LIBCPP_")
        },
        "actual_release_executor_libcxx_macros": {
            name: value for name, value in executor_macros.items() if name.startswith("_LIBCPP_")
        },
        "changed_current_release_witness_libcxx_macros": release_libcxx_macro_diff,
        "prior_non_include_compile_flags": old_flags,
        "current_non_include_compile_flags": new_flags,
        "libcxx_dependencies": current_headers,
        "expanded_comparison_bodies_sha256": witness_bodies,
        "actual_release_witness_bodies_sha256": release_bodies,
        "changed_dependencies": header_diff,
        "changed_comparison_bodies": body_diff,
        "changed_actual_release_witness_bodies": release_body_diff,
        "audit_matches_retained": accepted,
        "macro_evidence_scope": "Historical evidence retains seven selected macro values and an SDK-to-SDK libc++ macro diff under its prior compiler; it does not retain every prior compiler macro. Current witness and actual Release witness configurations are compared directly; native comparison traces remain required.",
    }
    with arguments.output.open("x", encoding="utf-8") as file:
        json.dump(report, file, indent=2, sort_keys=True)
        print(file=file)
    print(
        f"{len(current_headers)} dependencies, {len(witness_bodies)} comparison bodies; "
        f"{len(header_diff)} dependency changes, {len(body_diff)} witness body changes, "
        f"{len(release_body_diff)} Release witness body changes; "
        f"selected macro changes: {differences(retained_macros, selected)}; "
        f"accepted={accepted}"
    )
    return 0 if accepted else 1


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    raise SystemExit(main())
