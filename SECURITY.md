# Security policy

## Reporting a vulnerability

Report suspected vulnerabilities through
[GitHub private vulnerability reporting](https://github.com/gipidevdor/GlifiStore/security/advisories/new).
Include the affected commit, platform and compiler, a minimal reproducer using
synthetic data, expected behavior, observed impact and any relevant sanitizer
output. Keep credentials, personal information and production databases out of
reports. Do not post exploit details in a public issue before coordinated disclosure.

The maintainer is [@gipidevdor](https://github.com/gipidevdor). This project has no
dedicated security response team, guaranteed response time or bug bounty program.
If the private reporting form is unavailable, open an issue requesting a private
contact channel without including vulnerability details.

## Supported development line

Security fixes are considered on the current `main` branch. No stable release or
long-term support line is established for the relational prototype. Older tags,
experimental database files and the retired key-value implementation have no
promised maintenance or compatibility with the current engine.

## System and scope

GlifiStore is a C++23 embedded relational HTAP database prototype. The C++ API and
local CLI run with the host application's privileges. There is no network server,
user authentication, authorization layer or tenant isolation boundary in this
baseline. Applications are responsible for access control and for choosing trusted
database paths and filesystem permissions.

Review scope includes the public API, SQL frontend, execution engine, grammar
compiler, V3 binary codecs, paged commit and WAL recovery, native file access,
build tooling and GitHub workflows. The SQL engine publishes file-backed writes
through the V3 pager. The [architecture](docs/architecture.md) and
[specifications](docs/README.md) describe the active contracts.

## Trust boundaries and required properties

SQL text, bound values, grammar inputs and database/WAL bytes may be malformed or
attacker-controlled when an embedding application exposes them. Database contents
and query results can contain sensitive application data. Reaching the C++ API
still requires valid caller-owned objects, pointers and lifetimes as specified by
the API; callers with arbitrary native memory access are already inside the host
process boundary.

Security-relevant properties to assess include:

- Input handling must preserve memory safety and check sizes, offsets and arithmetic
  before allocation or access. Documented resource limits must reject excess work.
- Corrupt or truncated persistence must be rejected according to the storage
  contract, rather than read out of bounds or silently accepted as valid state.
- Statement failures must not retain partial changes; snapshot ownership and
  commit outcomes must follow the transaction contract. An indeterminate I/O
  result must not be treated as proof of rollback.
- SQL values and identifiers must not become shell commands or accesses to
  unrelated files. File operations must respect the explicit database/WAL paths
  and ownership protocol.
- CI for untrusted contributions must not receive publishing credentials or use
  privileged events to execute contributor code. Action updates require review.

These are review requirements, not a claim that all cases have been proven safe.

## V3 review points

- File admission checks the V3 anchors before opening the WAL of an existing
  database. Later reads validate reached pages and typed records. A successful
  open establishes root admission. A full graph check is a separate operation.
  [Storage contract](docs/spec/storage-v3.md)
- WAL recovery validates frames, target addresses and publication order.
  Grouped replay writes only a verified contiguous prefix. An uncertain
  publication requires the current owner to be closed and the file reopened.
  [WAL transfer model](docs/spec/models/v3-bulk-commit-transfer.md)
- The paged execution path checks statement work and byte limits before
  publishing an owning result. On-disk query and commit scratch use private,
  unlinked descriptors. Their contents remain application data and rely
  on the process and filesystem boundaries.
  [Private SQL rows](docs/spec/models/v3-private-sql-rows.md) ·
  [Private commit staging](docs/spec/models/v3-private-commit-staging.md)
- Shared SELECT metadata is eligible only for a checked owner and epoch.
  Each execution still binds its input parameters, checks file health and
  charges work against the statement's resource budgets.
  [Binding model](docs/spec/models/v3-paged-table-read.md#reusable-native-select-binding)

## Reportability and severity

Report reachable memory corruption, unintended data disclosure or modification,
unsafe file access, corruption acceptance, resource-limit bypasses and workflow
credential exposure. Explain the attacker's input control, required access and
impact in an actual embedding or build scenario. Correctness and data-loss reports
are welcome even when their security impact is uncertain; ordinary functional
bugs can use the [bug report form](https://github.com/gipidevdor/GlifiStore/issues/new/choose).

The lack of a built-in network listener affects reachability; an application may
still expose the API to remote inputs. No finding class is categorically suppressed
by this policy, and prototype limitations do not automatically make a vulnerability
an accepted risk. Severity and any risk acceptance require case-specific review.

## Known limitations

This prototype is not a security sandbox or an encrypted database. Complete fuzz,
allocation/I/O fault, concurrency and physical power-loss campaigns remain open.
Platform durability, independent verification and certification are not established.
See the [assurance status](docs/status.md) for recorded evidence and residual risks.
Use synthetic or disposable data when evaluating untrusted inputs.
