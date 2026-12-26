# Dense reclamation replay

The build script verifies the exact prior and candidate production source inventories from
the final evidence directory before linking the probe against each archive owner under the
private iteration directory. The earlier smoke verifies matching native results and exact
canonical bytes; its timing fields were excluded. The candidate probe independently passed
native clang-tidy with the retained command and tool version.

From the repository root, with the exact source trees and native Release builds already
reconstructed under the private iteration directory, copy the retained probe and scripts into
that directory. Rebuild and measure only when compilation, correctness tests and competing
benchmark processes are idle:

```sh
python3 -B "$iteration/dense-reclamation-build-probes.py" "$iteration" prior "$evidence/prior-source-sha256.txt"
python3 -B "$iteration/dense-reclamation-build-probes.py" "$iteration" candidate "$evidence/candidate-source-sha256.txt"
python3 -B "$iteration/dense-reclamation-campaign.py" run --prior "$iteration/dense-reclamation-prior" --candidate "$iteration/dense-reclamation-candidate" --scratch "$iteration" --output "$iteration/dense-reclamation-results"
python3 -B "$iteration/dense-reclamation-campaign.py" verify "$iteration/dense-reclamation-results"
python3 -B "$iteration/dense-reclamation-report.py" "$iteration/dense-reclamation-results"
```

The `run` target directory must be absent. Before and after the paired measurements, the
runner rehashes both native binaries and all four linked archives. The retained build
identity binds the complete native production source manifests, link argv and probe bytes.
When validating the accepted evidence directory directly, offline verification also checks
both adjacent source manifests and reconstructs every paired summary from accepted raw rows,
without opening deleted scratch databases or binaries. The expected inventory is 24
observations across four scales, three matched alternating pairs, and 64 summary statistics.
The separately retained fault-profile read-count line is an exact deterministic graph-read
witness with byte-identical native successors, outside the Release timing population.

For the separately retained 128-row diagnostic, reuse the exact same linked probes and run the distinct diagnostic runner with a new output directory.

```sh
python3 -B "$iteration/dense-reclamation-small-campaign.py" run --prior "$iteration/dense-reclamation-prior" --candidate "$iteration/dense-reclamation-candidate" --scratch "$iteration" --output "$iteration/dense-reclamation-small-results"
python3 -B "$iteration/dense-reclamation-small-campaign.py" verify "$iteration/dense-reclamation-small-results"
```

It regenerates the same logical prior seed and copies exact bytes within each diagnostic pair; the earlier primary seed was removed during its completed population cleanup. Eight diagnostic observations and sixteen paired statistics remain independent of the primary campaign.
