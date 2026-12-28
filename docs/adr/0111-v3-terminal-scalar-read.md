# ADR 0111 — End scalar file access before private result ordering

## Decision [I]

A durable scalar SELECT may release the shared file gate at its irreversible
transition from checked cursor evaluation to finalization of owned rows.
Retain lane admission through all pending cache changes and diagnostics.
Retain the original immutable root throughout the call. Require that every
subsequent value, sort key, coordinate and temporary page is privately owned
or an immutable statement borrow. A reader can return the result for that
earlier healthy generation while another generation is being installed.
If the writer fails after detachment, ordinary owner poison guards later
admissions. A detached query still completes according to its independent
SQL work and private storage contract.

Waiting until the end of sorting and result transfer would serialize
independent work with publication. Releasing during cursor I/O would allow
mutable registry, health and transport metadata to change during a checked
request. The terminal boundary keeps those checks under shared ownership
and preserves the single publication authority, epoch cap and recovery
format. It can leave writers waiting during row discovery and projection.

The [reader transition model](../spec/models/v3-concurrent-select.md)
defines guards, ownership, failure precedence and verification. Exercise an
ordered SELECT paused after the last page use, a competing publisher with
the old root still pinned, visible successors and lane reuse. Returning to
the conservative full-statement gate requires only retaining the lease's
shared access through finalization.

## Refinement for active aggregate scans

An admitted scalar cursor can also [pause between checked rows](../spec/models/v3-concurrent-select.md).
Every future access requires renewed shared ownership and a healthy owner.
Publication may advance during the pause. The pinned earlier statement root
remains the only authority for continuation. Transition to indeterminate
health before resumption prevents further evaluation under that owner.

Only advertised writer demand opens a cooperative scan window. This uses
the existing sole writer to own one advisory atomic bit. One observation
per admitted interval allows uncontended scans to keep their shared gate.
Borrowed transport can need an internal exclusive return and may conservatively
advertise through the borrow. A stale signal affects scheduling alone.
Deterministic fault observers can still suspend an ordinary admitted scan.

## Refinement for relational input staging

Apply the [same writer-demand protocol](../spec/models/v3-concurrent-select.md)
when a committed named source has fully copied a checked row to a private
relational stage. End the cell borrow before suspension. Retain every source
cursor and the statement root, then reacquire shared access and recheck
health before resuming. A later join can still probe the file through a
staged operand, so staging completion cannot authorize terminal detachment.
Private overlays retain uninterrupted access. This decision changes only
the scheduling opportunities during staging. The root, reclamation and
publication protocols keep their existing authority.

## Scalar cursor completion

Include direct dense and owning rows, inline TEXT candidates and the
serial range cursors in the [same grant](../spec/models/v3-concurrent-select.md).
Yield when the step has settled and transient callbacks have returned.
Keep the registration, full lane, order evidence and partial result until
the next step or ordinary unwind. Preserve first failure and terminal
handoff. An opt-in withdrawal can discard private output at each grant.

## Refinement for relational computation

Extend the same nonterminal offer to settled serial JOIN work in
[the cooperative input model](../spec/models/v3-concurrent-select.md).
An indexed walk may encounter many right duplicates for one probe, so
visit the boundary after each accepted output and preservation mark.
Also admit the completed right order entries, misses, preserved suffix,
settled dependent candidates and prepaid equality windows. Keep the same
permutation, budgets, lane and pinned epoch through every offer. A private
spool or point source may still require further authority. Resume only
after the ordinary shared health check. Keep ordering callbacks, speculative
tuple reads and worker batches outside this handoff. One step observes a
complete physical operation and carries no logical work authority.

## Refinement for relational windows

An admitted paged relational SELECT can offer the same shared access
after a [complete rank assignment](../spec/models/v3-concurrent-select.md#settled-relational-window-ordinals).
One ordinal settles after every slot of one specification succeeds, with
the keyed predecessor recorded. A slot may target private pages. No
key evaluation, live value borrow, worker or checked transfer spans this offer.
Keep the statement pin, lane and private owners until return or unwind.
This is a nonterminal pause. The detached scalar result tail has no gate
to lend. Initialization and final projection keep their existing
boundaries and can still defer publication. The existing grant size and
owner-health precedence continue to govern reentry.

The synchronous window sort also settles a step after comparing both
owning ordinals, destroying key scratch and deciding encounter ties.
The comparator can keep its scalar answer while the caller owns the
private permutation and the statement pin protects input. Resume before
returning the answer to the same sort. Never suspend inside key evaluation,
page access or permutation mutation. On rejection discard the private
sort state. Keep peer detection, result ordering and worker paths separate.

## Refinement for relational grouping

The [shared demand rule](../spec/models/v3-concurrent-select.md#settled-relational-grouping-input)
also applies to a fully visited input of the ordinary serial GROUP BY
membership scan. For an accepted input finish all bucket, member and
lookup-witness operations before making this nonterminal offer. For a
rejected input finish the WHERE evaluation. Keep the immutable operator
input, pinned statement and private grouping state on the synchronous
caller. No shared metadata access, comparator, scratch-cell borrow or
active index modification can participate in the pause. A health failure
precedes optional withdrawal. Existing scalar handoff, group emission,
worker boundaries, comparison accounting and logical limits stay in force.
