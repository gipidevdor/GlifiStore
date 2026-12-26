# ADR 0105 — Admit existing bounded group publication adaptively

## Decision [I]

Select the checked bounded group publisher automatically for prospective
overlapping file-backed mutation owners, with a separately configurable
automatic preference. Preserve the existing unconditional explicit group
preference and existing individual fallback. Use a bounded atomic participant
hint to avoid collection for the ordinary uncontended case and to end the
collection interval when the observed admitted participants are queued.

The [operational model](../spec/models/v3-automatic-group-admission.md)
specifies hint ownership, disqualification, bounded capacity, capture,
private context lifecycle and the independent publisher obligations. All
row/schema/key/version and durable checks remain under the existing group
and single-writer authorities. No new persistent format or recovery protocol
is introduced. The [paired local campaign](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/adaptive-group-results.md) verifies 240 observations across four writer counts and two table sizes, with exact reopened cells. Eight-writer steady paired throughput improves by 5.766× at 10k and 3.982× at 100k. Single-writer stale controls retain the cost of the bounded collection hint, including a 5.4% same-source throughput decrease at 100k. These admitted concurrent shapes support default activation with the explicit individual opt-out.
