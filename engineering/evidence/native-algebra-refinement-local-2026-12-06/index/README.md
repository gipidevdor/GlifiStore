# Packed-byte index split probe

Build both archive sets from the corresponding immutable native macOS Release
revisions. From the repository root, set `PROBE` to this directory and the
two build directory variables to the prior and current archive locations.
Archived observations and summaries accompany this recipe.
Run the probe before or after other timed workloads on the same host.

```sh
sh "$PROBE/build.sh" "$PRIOR_BUILD" "$PROBE/prior" "$PWD"
sh "$PROBE/build.sh" "$CURRENT_BUILD" "$PROBE/current" "$PWD"
python3 "$PROBE/run.py" "$PROBE/prior" "$PROBE/current" \
    "$PROBE/index-split-raw.csv" "$PROBE/index-split-summary.csv"
```

Each native process measures branch split and leaf insertion with split at
4 KiB and 16 KiB. The fixtures use ascending variable-width keys. An
exhaustive independent occupancy oracle chooses the earliest minimum before
the timed calls. Existing complete-page encoders generate the expected
images from that boundary. Each timed batch starts from the same source
spans prepared before its measurement. Exact comparison of every output byte
and the reported branch promotion follows the interval. One warm batch
precedes the seven measured batches of 64 calls. Seven fresh process pairs
alternate the arm order. Both arms must agree on each fixture's boundary
and encoded-image digests.
