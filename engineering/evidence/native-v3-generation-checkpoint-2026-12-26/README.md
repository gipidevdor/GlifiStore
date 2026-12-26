# V3 generation-paced maintenance and concurrent point preparation

This campaign covers explicit checkpoints with an optional generation interval,
exact-owner point plans and direct reads of qualified compact record locators.
The predecessor is the immutable local qualification object `0bc7d66e3e0ce38bf74ebaa8e69a25807858180d`.
The [native patch](native.patch.gz) identifies the measured product and tests.
The [verification plan](model.patch.gz) records the affected models.
The [measurement driver](measure.sh) runs the full mixed population and
the reopen boundary for composite keys with matched native builds.

The SQL catalogue and both durable anchors remain authoritative. A generation
hint can schedule a full census and has no independent authority over data.
Explicit checkpoints are separate from commit acknowledgements. A caller
must budget for a complete traversal at each eligible generation. The default
keeps physical release explicit. Persistent range retirement and validated
persistent negative index proofs remain open.

## Observed trade-offs

The 96 accepted Release observations cover 60 mixed trials and 36 composite
key trials. In the mixed trials, seven readers and one writer on
10,000 rows give 177.877 → 190.823 committed writes/s including the
final checkpoint. Delta read P99 moves from 402.500 to 174.958 µs.
The consolidated run gives 178.253 → 179.122 writes/s with
475.125 → 284.333 µs read P99. The two-client delta control
at 10,000 rows regresses from 204.87 to 179.42 writes/s.
Only three process pairs per layout contribute to each matched ratio. The
first reopened miss at one million rows takes 46.776 → 46.622 ms
against 5.667 µs for the reference. The first miss follows successful lookups and still
requires a full check of the authoritative rows. The next three probes repeat
the same absent tuple on the same owner, with a median of 1.958 µs for the
candidate. These probes exercise reuse within one generation.

The mixed and compound controls keep interval zero. The [maintenance test](../../../tests/paged_storage_tests.cpp)
and [owner test](../../../tests/v3_public_database_tests.cpp) exercise the
scheduled path. The earlier [physical baseline](../native-v3-dense-leaves-fold-release-2026-12-26/sparse-release-results.md)
covers the explicit primitive only. No physical saving or latency is attributed
to scheduling from that separate measurement.

[Campaign tables](results.md) · [Paired log](paired-raw.jsonl.gz) · [Composite log](pair-raw.jsonl)

## Reproduction on a native host

The local qualification reference `refs/glifistore/qualification/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d` names this exact preceding commit. Its Git object is reproducible with
the [commit body](prior-local-commit.txt) when the parent and tree are present.
The predecessor's [native reconstruction log](../native-v3-dense-leaves-fold-release-2026-12-26/native-reconstruction.log)
and [patch](../native-v3-dense-leaves-fold-release-2026-12-26/candidate-source.patch.gz) also reproduce
the measured prior production bytes from the preceding local baseline.

- Prior production inventory `b2c47858800001c14113baaeab484471267455723078d84a5657310186d4fb89`.
- Candidate production inventory `fc0d600945a45f2cfd6536e133caa8b4ecafa8e1bd25c4c246c87a89c6682e44`.
- Both use 206 native files and separate 296-path verification inventories.
  The paired system runner and composite probe bind source and binary identities.
  The [rejected prototype](declined-buffer.patch.gz) applies to the same prior
  input and includes a temporary array of decoded slots. The 1M reopened
  negative case moved from 47.041 to 47.958 ms. UPDATE preparation moved from
  74.381 to 79.707 ms. This exploratory code was discarded before admission.
  Its pilot observations contribute zero retained trials.

Use two clean detached source trees named prior and candidate at the indicated
Git object. In candidate apply the decompressed native patch before configuring the Release targets. The probe links
the Release candidate in candidate-build. Use measured-build for the system workload and candidate-build
for the composite oracle. Require source inventory equality in each checkout.
Keep the scratch directory private, use fresh outputs and serialize native trials.
The protected host check is [inconclusive](native-gate.log) on this OS build.
The serial durable writer remains responsible for all publication and barriers.

## Verification

The Release, address and undefined behavior, and instrumented coverage suites
each completed 131 tests successfully. Release and sanitizer installed consumers
also passed. The [first race pass](independent-tsan.log.gz) ran 51 concurrency
cases in four lanes and timed out on two analytical profiles after 60 seconds
during simultaneous builds. Both passed [in isolation](tsan-isolated.log.gz)
under the same 60-second limit with native formatting. There was no race
diagnostic across these invocations. The two logs together cover 51 distinct
cases. The [coverage bundle](coverage-review.tar.gz) retains 49 executable
scopes separately. An instrumented branch record has the scope of its binary.
No merged coverage percentage or physical power-loss qualification follows.

During development a change in the borrowed directory accessor left an earlier
caller and a later archive with different signatures. The [transition log](analysis-transition.log.gz)
records that intermediate link failure. The [final analysis](analysis-final.log.gz)
recompiled the affected objects with all enabled owners, then an unchanged
repeat checked the pinned formatting gate. Both measured source inventories
were verified after the builds. The [paired verifier](retained-verification.log)
independently checks the retained trials against the measurement contracts.

Start with [the setup script](native-setup.sh). From this project root run
the following with separate detached trees on the same recorded revision and
the candidate patch applied only to the candidate.

~~~bash
bash "$e/native-setup.sh" "$iteration"
bash "$e/measure.sh" "$iteration" prepare
bash "$e/measure.sh" "$iteration" run
bash "$e/measure.sh" "$iteration" verify
~~~

For offline replay from the exact candidate tree, use an absolute path for
the retained directory in the variable e. The original acquisition also
checked the clean preceding tree and all linked archives.

~~~bash
python3 -B engineering/paired_system_campaign.py verify "$e"
python3 -B "$e/pair_campaign.py" verify "$e" --boundary reopen
~~~

The [quality profiles](reproduction-quality.sh) require the repository root
with its pinned formatter. The independent sanitizer commands used two build
jobs and the instrumentation limits shown in the retained command file.
[Host admission](native-gate.log) and [repository check results](integrated.log.gz)
remain distinct controls.


## Integrity controls

- The release [scheduled storage and read overlap cases](target5.log.gz) ran before the [complete Release matrix](release-tests.log.gz).
- The generation counter remains an in-memory scheduling hint. The ordinary durability barrier and physical census are separate checks. The pin test preserves the exact page owner and the retry test observes a failed physical submission before any later success.
- The [static build](analysis-final.log.gz), [format pass](native-format-check.log), [installed Release consumer](install.log.gz), [coverage profiles](native-coverage.log.gz) and [documentation build](site.log) are retained independently.
- System trials rotate through delta, consolidated, prior, candidate and external reference arms. The process-level control covers one writer among clients. The [command matrix](commands.jsonl) gives the actual population order. The [raw mixed observations](paired-raw.jsonl.gz) retain CPU, storage and tail indicators, including slower cases. The controls evaluate a matched workload under this host and limited repetition.
