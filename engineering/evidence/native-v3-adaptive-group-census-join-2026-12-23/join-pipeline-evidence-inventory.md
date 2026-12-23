# Broad projected owner comparison replay

Baseline local source checkpoint `a00e9bf1a457d1ee2ce8d5dc2cc8bd76780cc82c`
binds the preceding qualified production manifest. The
candidate source manifest is
`f1f7b5b0ccaff973bc458acdda2ec828328689e54597be949cbe8123133c1f53`.
The paired probe and campaign remain byte-identical to the preceding
retained comparison. All four 1k/10k/100k query shapes run on independent
fresh read processes, with the original first call and seven repeat calls.
Each query checks all emitted ordered BIGINT cells against its exact oracle.

From the reconstructed candidate worktree after building both exact native
Release archives, copy the retained probe and runner into the same scratch
owner as the `prior` and `candidate` source worktrees and the `prior-build`
and `candidate-build` trees. The recorded scratch path was
`/private/var/tmp/glifistore-next.wne1hy2y`.

```sh
d=/private/var/tmp/glifistore-next.wne1hy2y
cd "$d/candidate"
python3 -B "$d/join-pipeline-campaign.py" build "$d" prior
python3 -B "$d/join-pipeline-campaign.py" build "$d" candidate
python3 -B "$d/join-pipeline-campaign.py" run "$d" "$d/join-pipeline-results"
python3 -B "$d/join-pipeline-campaign.py" verify "$d" "$d/join-pipeline-results"
```

The `run` target directory must be absent. Preserve the final files from one
uncontested accepted execution. The runner verifies both linked executable
and archive hashes before and after the benchmark, creates and removes private
fixture databases, records native invocation results and regenerates the full
summary. The retained linked identities also bind both source manifests and
the two included comparison headers for each arm. The offline validator
replays the recorded exact shape, order and result schema and reconstructs
all statistics from raw observations without rerunning timed queries.

The accepted directory includes the probe, campaign, both link identities
and commands, static analysis invocation and outcome, the execution log,
complete outputs and independent validator. There are 180 raw observations,
195 command records and 84 statistical summary rows. Native integrated
reader and execution tests independently cover the broad sequential range
and owner adoption. Generated binaries, fixture databases, object data and
analysis trees can be retired after verification and evidence retention.
