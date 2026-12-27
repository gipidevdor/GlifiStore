import csv
import pathlib
import statistics
import subprocess

root = pathlib.Path(__file__).parent
probes = {key: root / f"probe-{binary}" for key, binary in (("ref", "ref"), ("cand", "bounded"))}
cases = [
    (count, key, order)
    for count, key, order in (
        (12, "bigint", "ordered"),
        (12, "text", "late"),
        (50000, "bigint", "ordered"),
        (50000, "bigint", "late"),
        (50000, "bigint", "shuffled"),
        (50000, "text", "ordered"),
        (50000, "text", "late"),
        (50000, "text", "shuffled"),
    )
]
metrics = ("count_ns", "encode_ns", "decode_ns")
fields = ("rows", "type", "order", "round", "side", "sample", "bytes", "digest", *metrics)
with (
    (root / "paired.csv").open("w") as raw,
    (root / "summary.csv").open("w") as summary,
    (root / "peak.csv").open("w") as process_peak,
):
    raw_writer = csv.DictWriter(raw, fieldnames=fields)
    raw_writer.writeheader()
    peak_writer = csv.writer(process_peak)
    peak_writer.writerow(("rows", "type", "order", "round", "side", "peak_rss_bytes"))
    summary_writer = csv.writer(summary)
    summary_writer.writerow(("rows", "type", "order", "metric", "ref_value", "cand_value", "cand_over_ref"))
    for count, key, order in cases:
        results = {side: [] for side in probes}
        oracles = set()
        peak = {side: [] for side in probes}
        for round_number, sides in enumerate((("ref", "cand"), ("cand", "ref"), ("ref", "cand"), ("cand", "ref"))):
            for side in sides:
                run = subprocess.run(
                    ("/usr/bin/time", "-l", probes[side], str(count), key, order),
                    check=True, capture_output=True, text=True,
                )
                peak[side].append(int(next(
                    line.split()[0] for line in run.stderr.splitlines()
                    if "maximum resident set size" in line
                )))
                peak_writer.writerow((count, key, order, round_number, side, peak[side][-1]))
                samples = list(csv.DictReader(run.stdout.splitlines()))
                oracles.update((row["bytes"], row["digest"]) for row in samples)
                for sample, row in enumerate(samples):
                    raw_writer.writerow(dict(zip(fields[:6], (count, key, order, round_number, side, sample)), **row))
                # The first measured iteration is a cache warmup.
                results[side].extend(samples[1:])
        if len(oracles) != 1:
            raise RuntimeError(f"mismatched canonical bytes in {count}, {key}, {order}")
        for metric in metrics:
            ref, cand = [statistics.median(int(row[metric]) for row in results[side]) for side in probes]
            summary_writer.writerow((count, key, order, metric, ref, cand, f"{cand / ref:.4f}"))
        ref, cand = [statistics.median(peak[side]) for side in probes]
        summary_writer.writerow((count, key, order, "peak_rss_bytes", ref, cand, f"{cand / ref:.4f}"))
        raw.flush()
        summary.flush()
        process_peak.flush()
