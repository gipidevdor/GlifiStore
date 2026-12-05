# Direct construction of ordered BIGINT record blocks

- Requirements: GFS-STORAGE-001, GFS-PERF-RSS-001 and GFS-MODEL-001
- Authorities: [catalog codec bounds](catalog-codec-bounds.md) and
  [canonical primary-key validation](catalog-ordered-bigint-keys.md)
- Scope: private materialization of ordinary catalog bytes during reopen.

This is the historical boxed-pair decoder model. Native delta storage for
keyed non-null BIGINT schemas superseded that specialization. The
[current catalog decoder model](catalog-codec-bounds.md) defines the signed
block and key admission now used on reopen.

`M = (Q, D, Σ, →, Q0, Inv, Out)` refines the transition from
admitted delta extent to completed block. States are `Ready`,
`Constructing`, `Attach`, `Ordinary` and `Rejected`, with `Ready`
as the initial state. The ordered mode is available to an admitted
delta-only schema with exactly two non-null BIGINT columns and a
primary key when the existing block-size and order guards hold. The
ordinary mode retains the existing checked reader. Data is the
bounded cursor, prior key prefix, immutable input span, row geometry,
private candidate vector and existing decoder directory.

| State and event | Guard, transition and outcome |
| --- | --- |
| `Ready`, ordered mode | Clamp the requested rows to one block and reserve full cell capacity for the candidate. Verify that the remaining byte extent covers the occupied cells before reading. |
| `Constructing`, next pair | Check both physical tags. Read two signed 64-bit bit patterns in explicit little-endian order and check strict increase at the bound key ordinal. Construct each admitted cell directly as a BIGINT in the reserved capacity. |
| `Constructing`, missing bytes, unexpected tag or nonincreasing key | Discard the candidate and enter `Ordinary` with the original cursor, key prefix and directory. Run the existing row-ordered checks, including duplicate admission and first-failure precedence. |
| `Constructing`, complete | Commit the checked cursor and key prefix. Initialize unused tail slots, prepare block and directory owners, then enter `Attach`. |
| `Attach`, install | Insert the complete block and advance the private directory's logical row extent by the occupied rows. Reuse its capacity for later append under the ordinary owner rules. |
| Any state, allocation failure or final decode rejection | Release the private catalog and candidate state. Preserve the existing enclosing codec outcome and publication contract. |

Occupied slots are initialized once on the successful ordered path.
They equal the cells obtained by ordinary decoding because every BIGINT
bit pattern is admitted after its tag and schema are checked, and strict
signed key increase proves uniqueness against the prefix. The checked
cursor and key prefix advance together only after a complete block.
Speculative construction cannot establish a changed error order.
The source span and completed block addresses remain stable and no
partially constructed block is inserted into the directory. Future
generic appends still receive a fully initialized tail. Encoded bytes,
fixed-point metadata and publication use their existing contracts.

For `N` occupied cells and `C` cells per block, ordered work is
`O(N)` in decoder time and `O(N + C)` retained cells, with no second
block allocation overlapping the candidate on success. A rejected
attempt adds at most one block of work and one private allocation before
the ordinary fallback. A benign key inversion retires ordered mode
after replay; malformed input rejects. No I/O, work scheduling, wire
format or durability transition changes.

Verify exact re-encoding and layout metadata for both key ordinals, a
short tail and cross-block disorder. Inspect failed speculative blocks
with duplicate keys and later malformed cells to check first-error
precedence. Compare warm reopen and short-table controls with the same
source and payload on both builds.
