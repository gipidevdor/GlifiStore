# ADR 0112 — Bind direct SQL successors to their exact table change

Proposed for qualification under GFS-STORAGE-001 and GFS-TX-001.

The direct row writers already retain the qualified predecessor and settle
the cardinality of one table. Keep that information with the private plan.
Use it to carry admitted logical catalog accounting through a checked
rewrite, and to retain completed absence intervals for other tables that
the same writer explicitly kept immutable. Reuse depends on the admitted
transition and the actual successor. A similar name or generation number
alone cannot grant authority.

Collect the exact canonical byte debit of a variable-width DELETE while
its selected row is already owned by the predicate evaluator. Preserve
the dense BIGINT count formula. A charge beyond the catalog allowance
disables reuse and leaves the original diagnostics authoritative. Commit
uses only the settled scalar debit. No extra storage cursor or retained
payload is required.

The [accounting guard](../spec/models/v3-catalog-census-reuse.md#accounting-after-a-checked-direct-rewrite-i)
and [relation guard](../spec/models/v3-pair-index-refinement.md#complete-omissions-in-retained-tables-during-direct-dml-i)
bound the additional work before and after the existing acknowledgement.
Retain the complete ordinary check on any decline. Unchanged catalog
accounting cannot certify a point hit, a completed audit or a directory
rank. The admission decision cannot suppress the ordinary index probe.

This is volatile SQL preparation on one native owner. The catalog, file
format, log, snapshot registry and commit authority remain V3. To retire
the optimization stop issuing direct-plan facts. Existing files need no
conversion. Verify each successor against an independent reconstruction,
including key-set changes, retained epochs and failed transport. Native
qualification and latency evidence remain open.
