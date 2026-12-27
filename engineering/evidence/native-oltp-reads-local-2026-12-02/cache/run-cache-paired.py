"""Measure syntax reuse against the isolated previous engine source."""

import csv
import json
from pathlib import Path
from statistics import median
import subprocess
import sys


def syntax(executable):
    observations = []
    for case, iterations, elapsed, digest in csv.reader(subprocess.check_output([executable], text=True).splitlines()):
        observations.append(
            dict(case=case, ns_per_call=int(elapsed) / int(iterations), iterations=int(iterations), digest=int(digest))
        )
    assert [row["case"] for row in observations] == ["repeated", "fresh", "oversized"]
    return observations


def insertion(executable):
    raw = [json.loads(line) for line in subprocess.check_output([executable], text=True).splitlines()]
    assert raw[0]["build_configuration"] == "Release" and len(raw) == 73
    out = []
    for row in raw[1:]:
        assert row["verified_exact_rows"] is True
        out.append(
            dict(case=f"insert-{row['backend']}-{row['rows']}", ns_per_call=row["elapsed_ns"], iterations=1,
                 digest=[row[name] for name in ("count", "sum_value", "sum_id")])
        )
    return out


def campaign(directory, kind, measure, count, output, cases):
    executables = {variant: directory / f"{variant}-{kind}" for variant in ("control", "candidate")}
    for pair in range(1, count + 1):
        order = ("control", "candidate") if pair % 2 else ("candidate", "control")
        measured = {variant: measure(executables[variant]) for variant in order}
        assert len(measured["control"]) == len(measured["candidate"])
        for index, (control, candidate) in enumerate(zip(measured["control"], measured["candidate"])):
            assert all(control[field] == candidate[field] for field in ("case", "iterations", "digest"))
            case = control["case"]
            data = (control["ns_per_call"], candidate["ns_per_call"])
            cases.setdefault(case, []).append(data)
            print(json.dumps(dict(pair=pair, order=order, observation=index, control_ns=data[0],
                                  candidate_ns=data[1], case=case, iterations=control["iterations"],
                                  exact_oracle=control["digest"])), file=output)


def main():
    directory = Path(sys.argv[1]).resolve(strict=True)
    cases = {}
    with (directory / "syntax-paired.jsonl").open("x") as output:
        campaign(directory, "syntax-probe", syntax, 13, output, cases)
        campaign(directory, "prepared-insert", insertion, 3, output, cases)
    with (directory / "syntax-summary.csv").open("x") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("case", "samples", "control_ns", "candidate_ns", "paired_ratio"))
        for case, data in cases.items():
            writer.writerow(
                (case, len(data), median(a for a, _ in data), median(b for _, b in data),
                 median(b / a for a, b in data))
            )


if __name__ == "__main__":
    main()
