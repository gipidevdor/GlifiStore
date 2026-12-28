# ADR 0114 — Retain parsed SQL without pinning a catalog

Adopt the [operation model](../spec/models/explicit-sql-preparation.md) for
GFS-SQL-001 and GFS-TX-001. A thread-local exact match has a small lifetime
and a restricted size. Applications can instead pay for one parser result
and share that immutable program between calls. The program can outlive
the submitting owner. Binding still belongs to the executing snapshot.
A caller can prepare a statement before its table exists.

Pass opaque syntax through the existing execution boundary. Carry no
mutable per-call scratch, schema proof, cached result, implicit transaction,
worker or storage authority. This adds a native C++ API and one shared
owner per live program. It preserves SQL syntax, storage and the ABI of the
database handle. Callers reverting to text can discard the program without
settlement or file conversion. Native concurrent and failure checks are
required before qualification.
