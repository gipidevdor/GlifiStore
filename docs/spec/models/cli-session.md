# CLI transaction session

This model refines the line-oriented CLI in `cli/main.cpp` and delegates updates,
snapshot ownership and commit outcomes to the [engine](engine-concurrency.md).
The command line accepts one optional database path. The default is `:memory:`.
`--help` prints usage and returns success without opening a database.

## State, modes and transitions

`Q = {Arguments, Opening, Reading, Dispatching, Reporting, Closing, Done}` and
`Q0 = {Arguments}`. Data state includes an owning database, at most one owning
transaction, one reusable input buffer and a sticky failure flag. Modes are
file or memory storage, and autocommit or explicit transaction. The latter mode
is determined by whether the CLI owns an open transaction. The CLI reads and
dispatches on one thread. Borrowed input ends once dispatch returns.

| Event and guard | Outcome and successor |
| --- | --- |
| More than one argument | Print usage on stderr, then return 2. |
| Opening failure | Report the database error and return 1. |
| Complete line from stdin | Admit up to 1 MiB of bytes before the line ending, accept LF, CRLF or the last line ending at EOF. Dispatch one nonempty line. |
| Oversized line | Drain to its next newline or EOF, report a limit error and resume reading without dispatching any part of the line. |
| `.begin` in autocommit mode | Ask the database for a transaction. Enter explicit mode on success. A failed call leaves autocommit mode active. |
| `.commit` in explicit mode | Call the transaction's `commit()` once. Release the transaction and return to autocommit mode regardless of the result. Report the engine error on failure. |
| `.rollback` in explicit mode | Roll back the transaction and return to autocommit mode. |
| `.begin` in explicit mode, `.commit` or `.rollback` in autocommit mode | Report an invalid command state and keep the previous mode. |
| SQL statement | Execute through the owned transaction when explicit, otherwise through `Database::execute`. Print the ordinary row output on success and the engine diagnostic with its SQL byte offset on failure. With an explicit transaction, a failed statement leaves earlier private writes available for a later commit. |
| `.consolidate` in autocommit mode | Use `Database::consolidate`; report the result. During an explicit transaction, reject the command and preserve the transaction. |
| `.help` | Print usage and return to reading in the same mode. |
| `.quit` or EOF | Close the session. With an open transaction, roll it back and mark the session failed with a diagnostic. |
| Stream I/O failure or standard exception | Report failure and close the session, releasing any private transaction by RAII. |

Commands match complete lines. A CR immediately before LF or EOF is treated as
part of the line ending. SQL keeps its one-statement-per-line contract. Usage
errors have exit status 2. All other reported errors are sticky and yield exit
status 1 even when a later command succeeds. A successful session flushes stdout
and checks its stream state before returning 0.

## Invariants and verification

- The shell owns at most one transaction. Explicit writes become committed only
  through the engine's successful commit boundary. A commit that returns an
  error ends the shell transaction without an automatic retry. Its diagnostic
  keeps the original message and identifies indeterminate persistence explicitly,
  with a close-and-reopen diagnostic. Later commands pass through the engine's
  health checks.
- The active input buffer retains at most 1 MiB plus two bytes for the optional
  CR and the stream terminator. Draining may wait for more input, but it does not
  retain the remainder of an oversized line. There are no background workers or
  shell-owned disk writes.
- Finite DOUBLE output uses a locale-independent decimal spelling that parses
  back to the same DOUBLE, including the sign of zero. Convert into bounded
  temporary storage before sending the cell to stdout. A conversion failure
  ends the session through the checked error path. BIGINT, TEXT, BOOLEAN,
  NULL and tab/newline separators retain their existing representation.
- Process checks should exercise autocommit and explicit writes, visibility of
  pending writes, statement errors followed by commit, explicit rollback, EOF
  and `.quit` cleanup, invalid command modes, CRLF, exact and oversized limits,
  and reopen through a separate invocation. Check DOUBLE values that the old
  six-significant-digit stream format rendered identically, plus negative zero.
  The checks observe process status,
  output and the committed database through the same CLI entry point. External
  stream endpoint delivery, OS signals and injected allocation faults remain
  outside those checks.
