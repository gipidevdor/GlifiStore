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
