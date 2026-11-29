# Support

GlifiStore is an architectural prototype maintained on a best-effort basis. There
is no commercial support contract, guaranteed response time or long-term support
release line. Consult the [verification status](docs/status.md) before relying on a
behavior or platform claim.

## Where to ask

| Request | Where to go |
| --- | --- |
| Build, usage or architecture question | [GitHub issues](https://github.com/gipidevdor/GlifiStore/issues), using the question template |
| Reproducible bug or unexpected result | [GitHub issues](https://github.com/gipidevdor/GlifiStore/issues), using the bug report template |
| Feature or design proposal | [GitHub issues](https://github.com/gipidevdor/GlifiStore/issues), using the feature request template |
| Suspected vulnerability | The private reporting process in [SECURITY.md](SECURITY.md) |
| Contribution or review process | [CONTRIBUTING.md](CONTRIBUTING.md) and [GOVERNANCE.md](GOVERNANCE.md) |
| Conduct concern | [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) |

Search existing issues first. The [architecture](docs/architecture.md),
[API and transaction specification](docs/spec/client-semantics-v1.md),
[development guide](docs/development/code-style.md) and [roadmap](docs/roadmap.md)
explain current contracts and planned work.

## Help make a report actionable

Include the commit or version, operating system and architecture, compiler and
standard library, CMake version, build options, exact commands, expected behavior
and actual output. For database behavior, provide the smallest SQL or C++ example
and synthetic dataset that reproduces the issue. Mention whether the result changes
after reopen, if relevant.

Use disposable copies when investigating persistence problems. Do not attach a
real application database, credentials, personal data or secrets. Remove sensitive
paths and values from logs, and identify any redaction that affects reproduction.
If a report may expose a security vulnerability, use the private process instead
of posting the reproducer publicly.
