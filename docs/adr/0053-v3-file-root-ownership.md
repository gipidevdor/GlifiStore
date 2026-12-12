# ADR 0053 — Bind root epochs to the V3 file owner

Accepted on 2026-12-12 for GFS-V3-ROOT-EPOCHS-001 and GFS-STORAGE-001.

The V3 file owner issues snapshot epochs from a bounded registry associated
with its open lifetime. It stages a successor epoch from the checked root
boundary before arming a commit when its registry is active. Once the WAL
and anchors have completed ordinary publication, new snapshot acquisitions
retain the prepared owner without allocation. Older readers retain their
original epoch and submit references through that file scope.

This decision preserves the V3 encoding, the protocol for publication and
replay, and existing Reserve credit rules. Page reuse through general
retirement still requires an independent reclamation witness. The
[operational model](../spec/models/v3-file-root-ownership.md) gives the
ownership, failure, resource and native verification conditions.
