# Reference page-size control

The control uses the file-mode stock comparator at source
`5c23115931bee0b995cea1f1f4d99c6ce8c71dea`. Its fixture admits bulk INSERT
on the unkeyed table and UPDATE on the same integer primary key at 1,000
and 100,000 rows. Both sizes use the stock typed input generator and
verification after close and reopen.

1. **Configure.** Accept an explicit page extent of 4,096 or 16,384
   bytes. Open a fresh reference database under the assigned scratch
   directory. Assign its page size before WAL and schema creation.
   Record the effective page size, journal mode, FULL synchronization,
   full-sync flags, disabled autocheckpoint and cache budget.
2. **Measure.** Run each fixture on both engines from fresh files.
   Alternate the page-size order across six blocks of three pairs.
   A single audit binary runs both page sizes. The page assignment is
   outside every timed region. The existing timer in stock bulk ends
   after WAL retirement. For UPDATE, keep preparation, COMMIT and
   TRUNCATE checkpoint separate and retain their within-trial sum.
3. **Verify.** Accept a block only if the page-size readback and all
   non-page configuration fields agree across cohorts, the full stock
   result oracles pass, and the final files are owned and retired. The
   same signed KiB cache target is requested at both page sizes.
4. **Report.** Preserve serial observations and descriptive medians.
   Page-size speed ratios pair the same block and sample ordinal.
   The main file lengths and the WAL extents are logical file sizes.

The reference primary key uses its INTEGER PRIMARY KEY storage,
with no separately declared secondary index. The engine's own GlifiStore
persistence format and commit procedure are held fixed across the
control. Physical equivalence of the two formats and storage protocols
remains outside the measured invariant.
