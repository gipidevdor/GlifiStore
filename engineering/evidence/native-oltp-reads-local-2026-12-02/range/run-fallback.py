"""Re-run the unchanged unordered top-16 path away from faster point and range cases."""

import csv
import json
from pathlib import Path
from statistics import median
import subprocess
import sys


def main():
    scratch, repository = map(Path, sys.argv[1:])
    evidence = scratch / "evidence"
    source = repository / "engineering/evidence/native-reference-complete-local-2026-12-01/warm-reads.cpp"
    probe = scratch / "control/warm-fallback.cpp"
    edited = source.read_text()
    anchor = '    measure(test, automatic ? "glifistore_auto" : "glifistore", participants,'
    assert edited.count(anchor) == 1
    edited = edited.replace(anchor, '        if (test.name != "unordered_top_16") {\n            continue;\n        }\n' + anchor)
    probe.write_text(edited)
    obj = scratch / "control/warm-fallback.o"
    flags = json.loads((evidence / "reference-probe-flags.json").read_text())
    subprocess.run(["xcrun", "clang++", *flags, "-arch", "arm64", "-Ibenchmarks", "-Isrc", "-Iinclude",
                    "-isystem", "/opt/homebrew/opt/sqlite/include", "-c", str(probe), "-o", str(obj)],
                   cwd=repository, check=True)
    libs = [str(scratch / "control" / f"libglifistore_{part}.a")
            for part in ("engine", "grammar", "storage", "foundation")]
    binaries = tuple(scratch / variant / "warm-fallback" for variant in ("control", "candidate"))
    for index, binary in enumerate(binaries):
        overrides = [str(scratch / "candidate" / f"{component}.o")
                     for component in ("database", "executor")] if index else []
        subprocess.run(["xcrun", "clang++", "-arch", "arm64", str(obj), *overrides, *libs,
                        "/opt/homebrew/opt/sqlite/lib/libsqlite3.dylib", "-framework", "CoreFoundation",
                        "-o", str(binary)], check=True)
    cases = scratch / "cases"
    with (evidence / "ordered-range-fallback.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("mode", "rows", "query", "pair", "candidate_first", "iterations",
                         "baseline_elapsed_ns", "candidate_elapsed_ns", "exact_digest"))
        for mode in ("file", "memory"):
            durations = []
            for pair in range(1, 14):
                order = binaries if pair % 2 else tuple(reversed(binaries))
                values = {}
                for binary in order:
                    command = [str(binary), "glifistore", mode, "1000"]
                    if mode == "file":
                        command.append(str(cases))
                    values[binary], = csv.reader(subprocess.check_output(command, text=True).splitlines())
                    assert not any(cases.iterdir())
                control, candidate = [values[binary] for binary in binaries]
                assert control[:4] == candidate[:4] == ["glifistore", "1", "unordered_top_16", "16"]
                assert control[-1] == candidate[-1]
                writer.writerow((mode, 1000, control[2], pair, int(order[0] == binaries[1]),
                                 int(control[3]), int(control[4]), int(candidate[4]), int(control[-1])))
                durations.append((int(control[4]) / 16, int(candidate[4]) / 16))
            print(mode, "fallback baseline vs candidate median ns", *(median(x) for x in zip(*durations)),
                  "paired candidate/control", median(b / a for a, b in durations))


if __name__ == "__main__":
    main()
