# Extended native reference workloads

The comparison admits one engine, one durable fresh database, and one of three
workload families. Its output concerns the common SQL subset and the stated
fixture only. It complements the [scale measurement](native-reference-scale.md)
and the [performance targets](../capacity-performance-targets.md). A successful
observation is neither a durability qualification nor a claim of benchmark-suite
certification.

## State and transition model

| State and guard | Transition and observable outcome |
| --- | --- |
| Admission | Accept an engine, family, integer row count 10 to 100,000, observation count 1 to 512, and nonempty scratch prefix with absent destination and sidecars. Require a private scratch parent controlled by the runner. Invalid admission returns a failed process before opening the owner. |
| Fixture | Create a fixed schema and one transaction of deterministic rows, using at most 32 rows per bind. The reference owner uses WAL, full synchronization and a separate truncate checkpoint, as in the scale model. Sample setup separately. |
| Prepared | Complete consolidation in the consolidated native arm. All arms retain the same logical rows. A failed stage aborts the observation. |
| CRUD sample | Begin, execute one admitted statement, observe affected row count, commit and complete the reference checkpoint. Preserve separate execution and commit boundaries. Verify the resulting row(s) or proven absence outside the timed interval. Single insert and delete use a fresh temporary identity; the batch operations insert and delete a fresh temporary range. Updates overwrite an admitted key or interval with a deterministic value. Each sample pair restores the pre-insertion cardinality. A failed outcome or differing count/value rejects the entire observation. |
| Analytic sample | Issue a public query, consume its owned result through the client, then compare every row, column coordinate and encounter order where ordered. The full unordered projection uses an independent unique-ID coverage oracle. Nonindexed sorting uses a separately generated sorted permutation. Grouped joins use exact integer counts and sums. A bounded three-table join uses an independently calculated lookup of the dimension values. Window rank uses the independently sorted permutation. A failed or mismatched query rejects the observation. |
| Text sample | Vary the admitted text primary-key and payload byte lengths deterministically. Compare indexed present/absent key reads, an ordered key interval, unindexed equality and prefix predicates against exact generated strings. A subsequent committed update changes the variable-width payload on the selected key, with the same durable boundary as CRUD. UTF-8 ASCII fixtures remove collation and case-folding ambiguity. A mismatched byte, order, identity or final state rejects the observation. |
| Verified | Check the final relation cardinality, complete post-state of the scratch relation after mutations, and record the logical main and WAL lengths. Emit raw integer nanosecond samples only after every required check succeeds. Record process metrics before and after the sample interval and keep setup time distinct. |

The native authority owns each transaction exclusively until terminal commit. The
reference transaction is confined to the same connection. No operation overlaps
another in this tool. Each timed mutation includes its durable completion (and
reference WAL retirement), while the verification reads are outside that
operation's latency. The operation-level execution and commit observations are
subintervals rather than additional work. The sample interval for process
counters includes verification and observation overhead, which is not the sum of
individual SQL timers.

The input dimensions bound mutations to at most 32 affected rows, fixture rows
to at most 100,000 and all output row sets to at most the fixture cardinality. A
small dimension relation has eight entries and a second has four. The bounded
join emits at most 32 rows with unique dimension keys. The window rank operates
on at most 128 rows. No mutation inserts more
than 32 rows beyond the initial cardinality. Text cells contain at most 256 ASCII
bytes, with lengths dependent on key identity. Independent seed/oracle storage is
O(N) for N fixture rows. A read emits O(K) result cells, and the complete ordered
oracle takes O(N log N) comparisons and O(N) space. A full projected read takes
at least O(N) input and output work, and a materializing order at least O(N)
output; the sorted oracle is generated outside every timer. The grouped oracle
uses eight constant integer accumulators. The benchmark retains O(M) sample
durations and counters per operation family for M admitted invocations; work is
bounded by the operation count and input size. Runtime admission and failure in
the tested engine are observable outcomes, and a rejected run contributes no
successful latency sample.

SQL and binds, the scratch path and files, reference settings and measured
outcomes are independently checked at applicable boundaries. The runner must
provide a new private scratch directory per process, serialize independent
observations, bound its allocated disk budget and terminate a timed-out process
before removing its scratch tree. The tool does not delete existing files or
write outside the selected scratch database. Both data and output have explicit
finite bounds. There is no retry of a failed operation. Cumulative process
resource counters are observational and cannot establish equivalent physical
persistence. Process I/O attribution is distinct from device IOPS and device
write traffic. Empirical percentiles over a short sample sequence are descriptive
of that sequence. No universal p99, CPU efficiency or concurrency throughput
claim follows from this serial benchmark. BLOB is outside the common public
`Value` domain. These families use common relational operation patterns without
claiming compliance with external standardized benchmark specifications.
