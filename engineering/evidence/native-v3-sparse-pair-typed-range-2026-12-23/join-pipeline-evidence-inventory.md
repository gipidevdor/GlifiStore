# Typed range comparison replay

Baseline `189874f1e7c71f7783b82c4f9c540b000d3f7851`. The paired probe and campaign are byte-identical to their retained predecessor, with the original 1k/10k/100k shapes and three paired fresh read processes per arm, each containing the first call and seven repeat calls. Exact ordered BIGINT labels and cells are checked on each call.

From the GlifiStore checkout, after the exact prior and candidate Release archives have been built in the root-managed scratch:

```sh
d=/private/var/tmp/glifistore-sparse.8OtT4A
python3 -B "$d/join-pipeline-campaign.py" build "$d" prior
python3 -B "$d/join-pipeline-campaign.py" build "$d" candidate
python3 -B "$d/join-pipeline-campaign.py" run "$d" "$d/join-pipeline-results" > "$d/join-pipeline-run.log" 2>&1
python3 -B "$d/join-pipeline-campaign.py" verify "$d" "$d/join-pipeline-results" > "$d/join-pipeline-validator.log" 2>&1
```

The `run` target directory must be absent. Preserve the final files from one uncontested accepted execution only. The runner records exact probe and archive hashes before and after the campaign, creates and removes private fixture databases, captures each process invocation and raw result, and regenerates its summaries. The independent `verify` action replays and checks the raw schema, all exact coordinates, seed/read command order and summary rows; it does not rerun timed queries. The expected inventory is 180 raw observations and 84 summary rows.

Copy from scratch root into the final accepted evidence directory:

- `join-pipeline-probe.cpp`
- `join-pipeline-campaign.py`
- `join-pipeline-prior-identity.json`
- `join-pipeline-candidate-identity.json`
- `join-pipeline-final-candidate-link.log`
- `join-pipeline-run.log`
- `join-pipeline-validator.log`
- `projected-range-reader-preflight.log` (native regression scope)
- `join-pipeline-evidence-inventory.md`

Copy the complete file set from `join-pipeline-results/`:

- `join-pipeline-build-identity.json`
- `join-pipeline-environment.json`
- `join-pipeline-commands.jsonl`
- `join-pipeline-raw.jsonl`
- `join-pipeline-summary.csv`
- `join-pipeline-results.md`

If the final standalone probe static check is run, also retain `join-pipeline-probe-static-command.txt`, `join-pipeline-probe-static-tool.log` and `join-pipeline-probe-tidy.log`. The exact compile flags are captured by the linked probe identities and the candidate compile database under `join-pipeline-analysis/`. The command runs `clang-tidy` with the project configuration over that compile database. Generated binaries, intermediate object files, temporary database fixtures, discarded smoke controls and analysis build trees can be removed after evidence retention.
