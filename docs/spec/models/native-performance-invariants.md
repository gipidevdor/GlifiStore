# Native performance invariants

- Status [I]. Local verification is tracked separately.
- Requirements GFS-OPT-001, GFS-PERF-RSS-001 and GFS-REFERENCE-BENCH-001.
- Authority [execution algebra](execution-algebra.md) and
  [benchmark contract](../../../engineering/native-performance-invariants.json).
  The [qualification runner](../../../engineering/qualify_native_performance.py)
  applies the contract to the current pair of native builds.

The reference arm is a fixed accepted Release revision. The candidate arm is
the proposed Release revision. The workload runner owns its scratch fixtures
and borrows both executable sets only for synchronous child runs. A case
identifies an input shape, query or mutation phase, measured resource and
sample count. A change to workload, baseline or tolerance requires explicit
review and new retained observations.

| State and guard | Transition and outcome |
| --- | --- |
| `Proposed`, supported cases, input digests and native environment match | Resolve each configured Release build to its own clean Git source and exact requested revision. Refresh both configurations and build their engine archives before linking fresh probes against their own headers and libraries. Check matching uninstrumented build settings. |
| `Admitted`, both fresh probe sets linked | Record both source trees, archive and probe digests, and exact link commands. Alternate process order. Validate results and mutation witnesses with the pinned collector. Measure every admitted pair and preserve the raw observations in the new output directory. |
| `Measured`, the trace has the complete planned sequence | Require the ordered arms, positive measurements and exact case shapes for all samples. Compute the median of candidate divided by baseline within each pair using exact ratios. Control latency and peak RSS independently. |
| `Measured`, at least one ratio exceeds its limit | Return regression and identify every failing case. Keep the samples eligible for diagnosis. |
| Missing, invalid or incompatible input | Decline qualification and report the failed requirement. Retain any new logs and partial observations with the inconclusive outcome. |

Use the archived host model, architecture, operating-system build and Release
flags. Compare contract ratios using measures with the same setup, durability,
checkpoint and RSS boundaries. The selected TEXT cases cover the established
lookup, range and INSERT gains. A 21-pair control covers the short unary
in-memory DELETE. Seven pairs precede every other admitted limit. The current
latency margin is ten percent of the paired baseline. The peak RSS margin is
one percent. These are engineering tolerances for the listed native workloads.
Record a proposed tolerance change separately from a code candidate.

The RSS input digest uses the probe variant whose auxiliary catalog operation
calls the logical validator. The earlier variant compiled a retired encoding
operation even when invoking only the two protected query modes. Those modes
retain their original fixture generation, entry points, measured intervals and
result oracles. The reference revision, cohorts and tolerances are identical.

Validate correctness and the first checked failure through their existing
test suites. A timing pass carries no extra authority over SQL semantics.
Preserve the exact baseline revision even when benchmark samples leave the
live retention window. A supported benchmark invocation has bounded sample
counts, fixture sizes, child timeouts and scratch ownership. Limit checks
operate over the fixed recorded cases, with linear work in the samples read.

The runner owns the probe binaries and per-process fixtures under one private
temporary directory. The caller retains its configured build directories and
any logs written under the new evidence directory. Existing captured
observations remain reproducible through their campaign tools.
