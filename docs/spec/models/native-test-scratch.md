# Native test scratch ownership

Each native test invocation that needs disposable database files has an
independent scratch owner. Resolve a nonempty `GLIFISTORE_TEST_DIRECTORY`
as the parent when configured. Otherwise use the native temporary directory.
Create missing parents before acquiring a private child. Parent readiness
does not transfer ownership of that parent to the test.

| State and event | Guard and action | Destination |
| --- | --- | --- |
| `Unowned`, prepare | Resolve the configured or default directory and ensure it exists. | `ParentReady` or checked test failure. |
| `ParentReady`, acquire | Use exclusive native creation under the parent. Accept only the directory returned by that acquisition. | `Owned` or test failure with no cleanup authority. |
| `Owned`, run | Keep the acquired path stable. Derive deterministic case files and subdirectories only under this path. | `Owned`. |
| `Owned`, release | End borrows and release database handles. Remove the acquired child and its contents. | `Released`. |

Parallel executions never share a test root even if their clocks match. The
fixture's destructor only removes the child it acquired. A setup failure or
an unrelated existing entry supplies no cleanup authority. Each fixture adds
constant retained ownership metadata and one directory creation. Teardown work
is proportional to the entries created by the bounded fixture. Abnormal process
termination can leave that private directory for task cleanup.

Verify two fault schedules can run concurrently in the same configured parent
and release both roots. Exercise name acquisition independently of the SQL or
storage outcomes inside those roots. Only tests use this owner.
