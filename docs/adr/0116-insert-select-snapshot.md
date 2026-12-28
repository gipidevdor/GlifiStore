# ADR 0116 — Freeze the SELECT result before an atomic append

Adopt the [statement-local source snapshot](../spec/models/insert-select-snapshot.md)
for bounded INSERT from a query. Reuse normal transaction SELECT registration
and target staging. Complete the source on the exact epoch and previous
private edits before opening any writable destination. Release reader
authority before target staging. Shadowing the target with the growing
candidate would change self-copy, first errors and constraint outcomes.

Retain the ordinary result cap and accept the additional live result storage
during staging. Borrow its cells through the synchronous mutation only.
The writer reuses the ordinary target codecs and receives no separate marker
stream. Skip the autocommit shortcut that can publish on target checks alone.
A staged query keeps all table observations through commit. The format,
checkpoint debt, owner publication protocol and recovery rules are unchanged.

Retiring this refinement requires preserving existing data and withdrawing
the syntax, read-set registration and checked row adapter together. Further
streaming would need a separate source lifetime proof, especially for a
private source equal to the destination and an early destination error.
