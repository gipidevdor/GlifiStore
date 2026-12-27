"""Reproduce the complete native frontend measurements from the worktree root."""

import csv
import os
from pathlib import Path
from statistics import median
import subprocess
import sys
import tempfile


evidence = Path(__file__).resolve().parent
root = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else evidence.parent
base = "4b20a3be1ef261df8da2787de67ec0ed3a6a5626"
compiler = "/usr/bin/c++"
flags = [
    "-std=c++23", "-arch", "arm64", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
    "-Wconversion", "-Wshadow", "-Wold-style-cast", "-Werror=unused-result",
    "-Iinclude", "-Isrc",
]
release = ["-O3", "-DNDEBUG"]
sanitizers = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
environment = dict(os.environ, UBSAN_OPTIONS="halt_on_error=1")
profiles = [
    ("tokens", "update", 90_000), ("parse", "update", 35_000),
    ("tokens", "predicates", 65_000), ("parse", "predicates", 20_000),
    ("tokens", "comments", 90_000), ("parse", "comments", 35_000),
    ("tokens", "batch", 2_500), ("parse", "batch", 800),
]


def run(command):
    return subprocess.check_output(command, cwd=root, env=environment, text=True)


def object_file(source, destination, extra, generated):
    run([compiler, *flags, *extra, "-I", str(generated), "-c", str(source), "-o", str(destination)])
    return destination


def link(objects, destination, extra):
    run([compiler, "-arch", "arm64", *extra, *(str(obj) for obj in objects), "-o", str(destination)])
    return destination


with tempfile.TemporaryDirectory(prefix="native-lexer-", dir=evidence) as directory:
    work = Path(directory)
    prior = work / "lexer-before.cpp"
    prior.write_text(run(["git", "show", f"{base}:src/lexer/lexer.cpp"]))
    generated = work / "generated"
    grammar = generated / "glifistore" / "sql" / "generated_grammar.hpp"
    grammar.parent.mkdir(parents=True)
    compiler_tool = work / "grammar_compiler"
    run([compiler, *flags, *release, "tools/grammar_compiler/main.cpp", "-o", str(compiler_tool)])
    run([str(compiler_tool), "grammar/sql.ebnf", str(grammar)])

    platforms = [
        object_file(f"src/platform/sql_{part}_scan.cpp", work / f"{part}.o", release, generated)
        for part in ("space", "quote")
    ]
    parser = object_file("src/parser/parser.cpp", work / "parser.o", release, generated)
    after = object_file("src/lexer/lexer.cpp", work / "after.o", release, generated)
    before = object_file(prior, work / "before.o", release, generated)
    probe = object_file(evidence / "frontend_probe.cpp", work / "probe.o", release, generated)
    probes = {
        label: link([probe, parser, *platforms, obj], work / label, release)
        for label, obj in (("before", before), ("after", after))
    }
    reference_symbols = [
        "-Dtokenize=tokenize_reference",
        "-Dtokenize_scalar_quotes=tokenize_scalar_quotes_reference",
    ]
    verification = []
    for label, extra in (("optimized", release), ("asan-ubsan", sanitizers)):
        common = [
            object_file(f"src/platform/sql_{kind}_scan.cpp", work / f"{label}-{kind}.o", extra, generated)
            for kind in ("space", "quote")
        ]
        candidate = object_file("src/lexer/lexer.cpp", work / f"{label}-candidate.o", extra, generated)
        reference = object_file(prior, work / f"{label}-reference.o", extra + reference_symbols, generated)
        equivalence = object_file(evidence / "equivalence.cpp", work / f"{label}-check.o", extra, generated)
        test = link([equivalence, reference, candidate, *common], work / f"{label}-lexer", extra)
        verification.append(f"{label}: {run([str(test)]).strip()}")
    test_suite = object_file("tests/sql_tests.cpp", work / "sql_suite.o", release, generated)
    test = link([test_suite, parser, *platforms, after], work / "sql-tests", release)
    verification.append(f"optimized native SQL suite: {run([str(test)]).strip()}")

    observations = []
    for pair in range(1, 10):
        for phase, workload, iterations in profiles:
            variants = ("before", "after") if pair % 2 else ("after", "before")
            for variant in variants:
                observed = run([str(probes[variant]), phase, workload, str(iterations)]).strip().split(",")
                if observed[:3] != [phase, workload, str(iterations)]:
                    raise RuntimeError(f"probe returned mismatched fixture: {observed}")
                elapsed, checksum = map(int, observed[3:])
                if elapsed <= 0 or checksum <= 0:
                    raise RuntimeError(f"invalid probe sample: {observed}")
                observations.append((pair, variant, phase, workload, iterations, elapsed, checksum))
            if observations[-1][-1] != observations[-2][-1]:
                raise RuntimeError("paired probe checksum differs")
    released = int(run(["du", "-sk", str(work)]).split()[0])

(evidence / "verification.log").write_text("\n".join(verification) + f"\nRemoved {released} KiB in build outputs.\n")
with (evidence / "paired.csv").open("w") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(("pair", "variant", "phase", "workload", "iterations", "elapsed_ns", "checksum"))
    writer.writerows(observations)
summary = ["Nine alternating process pairs per phase and workload. Median ns per operation."]
for phase, workload, _ in profiles:
    medians = [
        median(t / n for _, v, p, w, n, t, _ in observations if v == label and p == phase and w == workload)
        for label in ("before", "after")
    ]
    delta = (medians[1] / medians[0] - 1) * 100
    summary.append(f"{phase:6s} {workload:10s} {medians[0]:10.2f} {medians[1]:10.2f} {delta:+.2f}%")
(evidence / "summary.txt").write_text("\n".join(summary) + "\n")
print("\n".join(verification + summary))
