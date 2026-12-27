# Explicit sparse maintenance reproduction

Use the native Release worktrees and exact source inventories of the parent campaign.
The host must admit Darwin `F_PUNCHHOLE` for the native ownership fixture. New
measurements require a private, fresh output directory and no concurrent builds,
benchmarks or validation workloads. The environment and all attributed metrics stay
associated with their own host. The scripts reject changes to the complete archive
inventory or immutable probe before and after the paired trials.

```sh
for file in sparse-release-probe.cpp sparse-release-build-probes.py sparse-release-campaign.py sparse-release-report.py; do
  cp "$evidence/$file" "$iteration/$file"
done
for arm in prior candidate; do
  python3 -B "$iteration/sparse-release-build-probes.py" "$iteration" "$arm" "$evidence/$arm-source-sha256.txt"
done
python3 -B "$iteration/sparse-release-campaign.py" run --prior "$iteration/sparse-release-prior" --candidate "$iteration/sparse-release-candidate" --scratch "$iteration" --output "$iteration/sparse-release-results"
python3 -B "$iteration/sparse-release-campaign.py" verify "$iteration/sparse-release-results"
python3 -B "$iteration/sparse-release-report.py" "$iteration/sparse-release-results"
```

The retained campaign has four fresh logical fixture sizes, each with a separate
blocked older-snapshot control. Its three pairs per size each alternate arm order.
Every pair starts from exactly the same fresh seed bytes including both stable
anchors. The process measurement uses `Database::checkpoint` alone on the exact
prior and `Database::release_unreachable_space` on the candidate. The former binds
the stable predecessor image as an idle reference. It provides no physical sparse
operation to time. Every candidate success includes the final full synchronization
for submitted physical release runs. The runner admits 24 measurements and
independently regenerates 40 paired statistics. Its offline verifier checks source
and binary identities, raw outcomes, allocation counters, per-shape SHA-256
stability, paired geometry, the exact native command inventory and every summary
cell. To replay from the retained evidence directory after removing the temporary
worktrees, run `python3 -B sparse-release-campaign.py verify .` from that directory.

The submitted page count includes previously sparse addresses in general. These
fresh fixtures admit only full checked nonzero inputs, so the exact zeroed-byte
oracle can compare each submitted address against the initial pages. `st_blocks`
measures allocation attributed to this file in 512-byte units. Native sparse hole
support and allocated-byte savings depend on the filesystem and retained copies.
Logical extent, credit certificates and future allocation are separate witnesses.
