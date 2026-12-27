# Exact BIGINT SUM on a complete column segment

The existing [explicit consolidation](catalog-wide-consolidation.md) and
[catalog decoder](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/catalog-codec-bounds.md) build BIGINT bounds while visiting
every cell of an eligible immutable base column. Extend each such summary
with the modulo-2⁶⁴ sum of its BIGINT values. A NULL contributes no addend.
The existing preparation threshold of 256 rows determines whether the
summary exists.

| State and event | Guard, transition and outcome |
| --- | --- |
| Prepare column or decode | Extend the private bounds summary from the same admitted cell visit, computing the integer extrema, NULL flags and sum together. Encode the catalog from the checked schema and row cells. |
| Prepare split column | Each worker extends its own summary over its disjoint row range. The caller combines all completed summaries by taking extrema over present values, ORing NULL flags, and adding the unsigned sums modulo 2⁶⁴. |
| Publish or discard | Move the complete segment through the existing checked commit path. Failure leaves the previous owner observable. Readers retain the immutable summary with the segment they already own. |
| Evaluate direct SUM | After ordinary binding and the existing depth guard, require a nonempty group covering the full retained base, no member list, no input delta and a BIGINT operand column. Require the existing bounds slot. A complete all-NULL column gives SQL NULL. |
| Prove prefixes | For row count `N`, require every present cell to be at least `INT64_MIN/N` and at most `INT64_MAX/N`, with signed division truncated toward zero. NULLs contribute zero to this bound. Every ordered prefix of at most `N` terms then fits in BIGINT, so the modular sum identifies the exact signed result. |
| Admit or fall back | Charge two units per row in the existing projection's evaluation position and return the exact sum or SQL NULL. If the bound cannot prove prefix safety, retain the existing encounter-order expression evaluator and its first error. |

The admission check uses the validated segment owner and proves that each
direct operand access and each ordered prefix succeeds. The single charge
therefore produces the same result or execution-step error as the ordinary
pair of work charges per row. A nonempty group on a base-only input may
instead read a [dense BIGINT column](consolidated-bigint-columns.md) directly.
Visit the same member ordinals in encounter order and charge two units before
each checked addition. Every prefix before adding the current cell is identical
to the scalar sequence. If only one of its two work units remains, the
statement fails before arithmetic in either path. Mixed layouts, ordinary
filtered columns, materialized input and other operands retain the scalar
path. Both ordered paths detect an overflowing prefix before a later
cancelling value. Approximate values keep their original evaluation order.

The metadata adds one 64-bit word per previously admitted bounds slot and
one unsigned addition per present cell within the existing setup and decode
visits. An admitted query uses constant work and temporary space after
column resolution. Verify mixed signs, nullable and
all-NULL columns, success and failure across work exhaustion, cancellation of
an overflowing prefix, split-range merging, reopen and pinned snapshots.
Measure repeated queries separately from consolidation and reopen setup.
