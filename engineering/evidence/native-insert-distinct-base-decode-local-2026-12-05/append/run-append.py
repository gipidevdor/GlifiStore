# SPDX-FileCopyrightText: 2026 GlifiStore contributors
# SPDX-License-Identifier: BSD-3-Clause

"""Record serial matched append observations in fresh processes."""

import argparse
import csv
import json
from pathlib import Path
import statistics
import subprocess


def observe(binary, rows, added, kind):
    result = json.loads(subprocess.check_output([binary, str(rows), str(added), kind], text=True))
    assert (result["rows"], result["appended"], result["mixed"]) == (rows, added, kind == "mixed")
    assert result["staged_ns"] > 0 and result["rollback_ns"] >= 0
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior")
    parser.add_argument("candidate")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir()
    with (args.output / "append.jsonl").open("w") as raw, (args.output / "append.csv").open("w") as report:
        summary = csv.writer(report, lineterminator="\n")
        summary.writerow(["rows", "appended", "kind", "pairs", "metric", "prior_median", "candidate_median"])
        metrics = ("staged_ns", "rollback_ns", "staging_peak_bytes")
        variants = [("prior", args.prior), ("candidate", args.candidate)]
        scenarios = [(17, 1, "append"), (1000, 256, "append"), (90000, 1, "append"),
                     (90000, 4096, "append"), (17, 1, "mixed"), (90000, 1, "mixed")]
        for rows, added, kind in scenarios:
            samples = {name: [] for name, _ in variants}
            for repeat in range(11):
                order = variants if repeat % 2 == 0 else list(reversed(variants))
                for name, binary in order:
                    observed = observe(binary, rows, added, kind)
                    raw.write(json.dumps({"repeat": repeat, "variant": name, **observed}) + "\n")
                    samples[name].append(observed)
            for metric in metrics:
                medians = [statistics.median(sample[metric] for sample in samples[name])
                           for name, _ in variants]
                summary.writerow([rows, added, kind, 11, metric, *medians])


if __name__ == "__main__":
    main()
