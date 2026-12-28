# Narrow V3 BIGINT rows with one exceptional lane

This refinement of [compact BIGINT rows](v3-compact-bigint-rows.md) and
[typed row values](v3-row-values.md) admits a lossless representation of a
row of C nonnullable BIGINT columns, 8 ≤ C ≤ the existing inline tagged
width. Eight columns guarantee that even the exceptional form saves at
least eight payload bytes against the signed 32-bit compact carrier.
Highly compressible rows may have an arbitrary exceptional ordinal and
value, including either signed 64-bit endpoint. There are no assumptions
about primary key placement or the distribution of another row.
The packed table publication route selects this carrier when available.
Direct singleton record replacement retains its ordinary tagged writer.

The common `GRC3` prefix uses mode 3 at byte 4. Bytes 5 and 6 encode the
one-based exceptional ordinal in little-endian order, or zero when absent.
Byte 7 is zero. Exactly C signed 16-bit little-endian lanes follow, with
a zero placeholder at the exceptional ordinal. An exception adds exactly
eight trailing bytes with its signed 64-bit value, which must be outside
the signed 16-bit domain. Other lane patterns retain their exact signed
values. The physical extent is 8 + 2C + 8E, with E in {0, 1}. The logical
cell charge remains 9C, including the exception and projection skips.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Checked source and detached bounded scratch of maximum narrow extent | Attempt signed narrowing in schema order. Store each narrow lane, track at most one out-of-domain ordinal, and retain its exact full-width value. A second exception declines the carrier. | On success publish only the exact written extent. On decline, ordinary 32-bit or tagged encoding restarts on the same private checked source and scratch. |
| Owning decoder reaches a mode-three record | Check common prefix, admitted nonnullable schema, ordinal, exact extent, reserved byte, zero placeholder and exceptional value domain, before accepting logical byte budget or decoding. | A complete typed owning row, the reached corruption diagnostic, or the ordinary logical byte-budget rejection. |
| Checked dense cursor has the exact BIGINT schema | Check mode-three extent and the same logical allowance, decode native signed lanes and replace the optional placeholder. | Complete borrowed output on success. A declined speculation retains the ordinary decoder's first-error authority. |
| Direct projection or exact tagged mutation witness | Use the checked constant-stride narrow lane or complete exception at its exact ordinal. Validate every requested coordinate and compare the witnessed source in original order. | Exact projected signed values or witness rejection without publishing a provisional result. |
| Unknown mode, malformed exception or shape and extent mismatch | Decline before lending lane coordinates or reading an unadmitted address. | Corruption through the ordinary reached-record path. |

The narrow attempt performs one linear pass, with at most two four-lane
scalar rechecks on groups containing exceptions before success or decline, with
O(C) time, O(C) bounded detached bytes shared with the existing compact
attempt, and O(1) exceptional state. A declined attempt followed by the
ordinary paths remains O(C) time and O(C) scratch, including adversarial
late second exceptions. The canonical output requires Ω(C) reads and
writes. Validation of the narrow stream before access is O(1) because
all ordinary signed 16-bit patterns are valid. The exceptional ordinal,
placeholder and full value are each bounded before use. Native ARM64
vector groups verify exact sign-extension on narrowing. Decode widens
complete signed 16-bit groups, with an ordinary scalar tail and at most
one checked overwrite. Owning materialization is Θ(C), projection of K
admitted ordinals Θ(K), and exact expected record comparison O(C). The
previous nine-byte canonical stream is unchanged. Record page and WAL
frame admission still use the actual prepared extent and existing limits.
Preflight may use the checked lower bound of the all-narrow extent.

For a checked tagged source on little-endian Darwin ARM64, four complete
cells admit the same narrowing test as four native words. In a group of
36 bytes the four unaligned, eight-byte reads start at 1, 10, 19 and 28.
Each ends before the next tag or exactly at the group end. Tags were
validated by the source binding. Compare all four signed words with their
sign-extended low 16 bits. Only exact agreement permits the collective
store and advancement by four ordinals. On disagreement replay that
group from its original ordinal with the unchanged exceptional state,
stopping at the second exception. Fewer than four remaining cells use
the same ordinary lane writer. Test within-group and cross-group pairs
of exceptions and tails of zero through three cells. This refinement
keeps the preceding bounds, failure order and detached output contract.

Verify exact signed endpoints, every exceptional position, all-narrow
rows, second-exception and width fallback, unaligned wire spans and scalar
tails, old modes, malformed ordinal/placeholder/exception/trailing bytes,
nonnullable schema and exact logical budgets. Verify actual durable rows
and mixed carrier modes, exact canonical tagged point witnesses, point
mutation, consolidation, reopen and pinned snapshots. Compare physical
file length, I/O, native latency and residency with the immediate prior
source on small, mixed-width and wide durable workloads before accepting
the default.

Admit the tagged vector loop from eight cells, enough for two full groups.
The native width-four and width-five controls exposed an exceptional-lane
replay penalty when only a single group was available. Short rows take
the ordinary scalar loop. Once admitted, use every complete quartet and
finish its zero to three residual cells in ordinal order.
