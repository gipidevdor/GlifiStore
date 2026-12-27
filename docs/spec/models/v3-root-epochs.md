# V3 root epoch registration

- Status **[I]** bounded root registration for a serialized writer.
- Requirement `GFS-V3-ROOT-EPOCHS-001` under the v3 paged ownership gate.
- Composition [final page ownership](final-paged-htap.md) and [immutable publication](../concurrency-v1.md#immutable-snapshot-publication).

## Owners, modes and bounds

An `EpochRegistry` is local to one exclusive database owner and one nonzero
database identity. A successful create reserves storage for 1 to 4,096 entries
and starts with an empty registry. The file owner serializes registration
and quiesces all operations before registry destruction. Scope and owner
checks may overlap each other under shared access excluding registration.
An entry records a generation
and a weak pointer to the immutable `RootEpoch` for that generation. The
entries are ordered by generation. Publisher nodes, prepared tokens, readers
and other retained holders share strong owners under the existing immutable
publication contract. Distinct holders can release independently on other
threads. Borrowed `Anchor` and `RootSet` references expire with their strong
owner. Retained root owners can outlive the registry.

Callers supply descriptors admitted by the v3 file owner or by checked
preparation of a private target. Registration checks local identity, matching
generation and high water, the root reference and credit count bounds. A
synthetic zero generation has zero high water, no tree references and zero
credits. Authority for the page graph, retirement and persisted bytes remains
with the file owner and the writer's allocation plan.

## Guards and outcomes

| State and event | Guard and effect | Result |
| --- | --- | --- |
| Empty or populated registry, register | Validate the descriptor and remove expired entries. Reject an already registered generation. | `invalid_argument` for bad descriptors, `conflict` for a duplicate observed during admission. |
| Valid distinct registration, reserve | Require room for the new entry. Allocate an immutable descriptor copy and insert its weak record before returning the strong owner. | Strong root owner, or `busy` at the epoch bound and `limit` on allocation failure. |
| Registry, inspect floor | Scan in ascending generation order. Return the first generation whose weak owner can acquire a strong reference. | The earliest retained generation at that acquisition, or an empty result if all entries have expired. |
| Registry, inspect candidate owner under file serialization | Require its scope, search the bounded sorted generations, then compare the registered and supplied control blocks for the same generation. | An exact-owner witness for optional borrowing. It holds no epoch and changes no registry state. |
| Owner, release | Destruction of the final strong reference expires its weak record. The next registration may reclaim that slot. | Other epochs remain registered; release has no registry access or callback. |
| Registry, destroy | End all registry operations and release its weak records. | Strong owners keep their immutable descriptors alive. |

Allocator failure during `create` or `register` returns `limit` even when
diagnostic text cannot allocate. The diagnostic is empty in that case. A
concurrent release can make room after an admission observes `busy` or remove
the last owner of a generation after a duplicate check. An otherwise
permitted writer can retry.

## Invariants and refinement obligations

The registry owns at most its configured capacity of weak entries and has
at most one live entry for each generation. Expired entries cannot become
live again. A successful registration precedes preparation and exposure of
a publication node for that epoch. An unsuccessful registry operation keeps
all extant strong owners and descriptors valid.

While the serialized writer inspects the floor, another thread can only
remove a generation by releasing its final strong owner. Promotions through
`weak_ptr::lock` are atomic and retain the sampled epoch for the observation.
By ascending order, every smaller registered generation has already expired
when a live generation is sampled. If every promotion fails, the registry is
empty at the last observation. In allocator composition, registration stays
serialized with planning and the sampled floor can only rise during plan
validation. Other reuse constraints still govern allocation.

Inspect scans at most the configured number of entries. Registration may
compact or shift at most that many entries and allocate one immutable root
descriptor. Standard shared ownership has its own progress assumptions.

Verify duplicate and capacity refusal, exact floor under different release
orders, concurrent last-owner release, immutable descriptor copy, lifetime
after registry destruction, and preparation and publication through existing
`ImmutablePublication`. The [native fixture](../../../tests/paged_epoch_tests.cpp)
exercises these transitions, including sustained allocation failure and retry.
File-owner integration and durable reuse permission require their own
transition witnesses.
