# CLI transaction session

This model refines the line-oriented CLI in `cli/main.cpp` and delegates updates,
snapshot ownership and commit outcomes to the [engine](engine-concurrency.md).
The command line accepts one optional database path. The default is `:memory:`.
`--help` prints usage and returns success without opening a database.

## State, modes and transitions

`Q = {Arguments, Opening, Reading, Dispatching, Flushing, Reporting, Closing, Done}` and
`Q0 = {Arguments}`. Data state includes an owning database, at most one owning
transaction, its line input storage and a sticky failure flag. Modes are
file or memory storage, and autocommit or explicit transaction. The latter mode
is determined by whether the CLI owns an open transaction. Standard output and
standard error each select terminal or byte-stream presentation at startup.
The CLI reads and
dispatches on one thread. Borrowed input ends once dispatch returns.

| Event and guard | Outcome and successor |
| --- | --- |
| CLI process starts | Admit the native broken-pipe disposition before opening a database. The executable receives stream errors as checked output failures. Failure to configure the process returns 1. |
| More than one argument | Print usage on stderr, then return 2. |
| Opening failure | Report the database error and return 1. |
| Complete line from stdin | Admit up to 1 MiB of bytes before the line ending, accept LF, CRLF or the last line ending at EOF. Dispatch one nonempty line. |
| Oversized line | Drain to its next newline or EOF, report a limit error and resume reading without dispatching any part of the line. |
| `.begin` in autocommit mode | Ask the database for a transaction. Enter explicit mode on success. A failed call leaves autocommit mode active. |
| `.commit` in explicit mode | Call the transaction's `commit()` once. Release the transaction and return to autocommit mode regardless of the result. Report the engine error on failure. |
| `.rollback` in explicit mode | Roll back the transaction and return to autocommit mode. |
| `.begin` in explicit mode, `.commit` or `.rollback` in autocommit mode | Report an invalid command state and keep the previous mode. |
| SQL statement | Execute through the owned transaction when explicit, otherwise through `Database::execute`. Print the ordinary row output on success and the engine diagnostic with its SQL byte offset on failure. With an explicit transaction, a failed statement leaves earlier private writes available for a later commit. |
| Render a dynamic text span on a terminal | Walk its bytes in order. Preserve printable ASCII and well-formed UTF-8 outside C0, DEL and C1 control code points. Render other bytes as `\xHH` before they reach the terminal. The CLI writes its own row and field separators. |
| Render a dynamic text span to a byte stream | Write the existing bytes and preserve redirected TSV and diagnostic output. |
| `.consolidate` in autocommit mode | Use `Database::consolidate`; report the result. During an explicit transaction, reject the command and preserve the transaction. |
| `.help` | Print usage and return to reading in the same mode. |
| A command completes or reports a recoverable failure | Flush stdout before dispatching another command. The first detected output failure ends dispatch, preserves prior acknowledged commits and closes any active transaction through the ordinary rollback path. Report the output diagnostic and return 1. |
| `.quit` or EOF | Close the session. With an open transaction, roll it back and mark the session failed with a diagnostic. |
| Stream I/O failure or standard exception | Report failure and close the session, releasing any private transaction by RAII. |

Commands match complete lines. A CR immediately before LF or EOF is treated as
part of the line ending. SQL keeps its one-statement-per-line contract. Usage
errors have exit status 2. All other reported errors are sticky and yield exit
status 1 even when a later command succeeds. A successful session checks the
flushed stream state before returning 0. The process owns the broken-pipe
disposition. Library clients retain their process signal policy.

### Command descriptor refinement

The immutable descriptor table supplies the exact names and order for both
command classification and the usage command list. After reading a nonempty
line, a leading dot admits at most six complete-name comparisons. Each command
dispatch returns a checked outcome, either resume input, enter Closing or
report a recoverable error. A match for `.quit` selects Closing with the
transaction owner's state intact so the session performs its usual rollback.
Other commands preserve or change the transaction mode according to their
existing guarded transitions. Unmatched lines and lines beginning with any
other byte take the existing SQL route with their original bytes and
diagnostic offsets. The executable's argument checks and the `.help` command
use the same compile-time usage bytes.
Each usage path applies its existing stream check and return status.

Each advertised name maps to exactly one command, and each described command
has exactly one name. The usage list is the descriptor sequence joined by the
command separator between the fixed heading and the final LF. Classification
essentially inverts that mapping for complete names. It returns SQL for a
non-command line and never removes bytes from the input. Verify the descriptor
laws and exact usage reconstruction during compilation. The composed session
retains `failed₁ OR failed₂` across continuing commands and preserves the
transaction owner required by the next step. A terminating command bypasses
the next dispatch and transfers its live owner to session cleanup.

For `K` descriptors and maximum command-name length `L`, classification takes
`O(1)` time on ordinary SQL and at most `O(K L)` byte work on dot-prefixed
input, independent of SQL line length after the line has been read. It uses
constant temporary space, retains only the static command and usage bytes and
performs no I/O. Usage emission takes time proportional to its fixed byte
count. Verify exact usage on stdout and stderr, full-line matching, fallback to
SQL and the existing EOF, quit, active rollback and closed-pipe outcomes.

## Invariants and verification

- The shell owns at most one transaction. Explicit writes become committed only
  through the engine's successful commit boundary. A commit that returns an
  error ends the shell transaction without an automatic retry. Its diagnostic
  keeps the original message and identifies indeterminate persistence explicitly,
  with a close-and-reopen diagnostic. Later commands pass through the engine's
  health checks.
- Reporting an empty engine message uses static text. A resource limit reports
  that limit, and an indeterminate outcome reports the recovery instruction by
  itself. Other empty messages report an operation failure. Nonempty messages,
  SQL offsets and the session's transition after an error keep their existing
  meaning. Reporting does not construct an owning message to fill the gap.
- The session's line reader owns 4 KiB of short storage and its optional long
  buffer. A line view requires a live lvalue reader and expires at its next
  read. An input segment may use one byte for the stream terminator. If the
  first read fills the short storage before reaching LF or EOF, allocate the
  long buffer, copy only the extracted bytes and continue from the same
  stream position. Subsequent lines use that buffer directly. If allocation
  fails, the session exits through the checked outer exception boundary and
  releases its active transaction.
- The long owner has room for 1 MiB plus the optional CR and stream terminator.
  The input loop makes at most two bounded reads per line and copies at most
  4,095 bytes once in a session. The first stream failure takes precedence over
  length classification at either read or during draining. The reader counts
  the delimiter only when consumed and normalizes one trailing CR at LF or
  EOF. The writable span starts after the previously extracted prefix. Its
  extent and the recorded read count bound the final view. Oversized input drains to
  LF or EOF without further retained bytes. For a received line of `L` bytes,
  input work is `O(L)` with constant temporary state. Short sessions use the
  bounded stack storage alone for line input.
- Finite DOUBLE output uses a locale-independent decimal spelling that parses
  back to the same DOUBLE, including the sign of zero. Convert into bounded
  temporary storage before sending the cell to stdout. A conversion failure
  ends the session through the checked error path. BIGINT, BOOLEAN,
  NULL and tab/newline separators retain their existing representation.
  Terminal text admission applies to values from SQL or a database and to
  dynamic diagnostic messages. This presentation expects a directly attached
  UTF-8 terminal that interprets decoded control code points. Printable Unicode
  can still be visually ambiguous. Malformed UTF-8 advances by one byte without
  retaining partial decoder state. A terminal span of `B` bytes takes `O(B)`
  work, constant auxiliary space and at most `4B` output bytes. Valid runs
  are written together. An entirely valid span goes directly to the stream.
  After the first escaped scalar, collect short printable runs and complete
  escape sequences in a 1 KiB buffer. Flush before writing a long valid run
  directly or before the next piece would exceed the buffer. This preserves
  byte order, including across chunk boundaries, and makes each write after
  escape admission carry a complete piece or the preceding buffered prefix.
  For repeated escapes or short alternating pieces the number of stream
  writes is bounded by the emitted extent divided by the chunk size, up to a
  constant factor and a final partial write. The session still checks stdout
  after each dispatched command. A diagnostic retains its failure status if
  stderr cannot deliver it. Pipe and file destinations retain their
  byte-stream output contract. Verify both destinations using printable
  Unicode, an embedded separator and a checked diagnostic on a native
  pseudo-terminal. Also verify multiple chunks, a long printable run and a
  multibyte control in the same terminal result.
- Flushing adds at most one stream check per dispatched command and one on
  exit. The output path consumes only existing rendered values and bounded
  stream buffering. The CLI provides no delivery acknowledgement beyond the
  stream outcome available to the process.
- The CLI owns its standard streams for the life of the process. It unties
  standard input from standard output because it emits no read prompt and
  successful dispatch already crosses the explicit flush boundary. The
  stream helper observes both the C++ state and the native output error flag.
  A detected output failure is sticky through `Closing`. Roll back an active
  transaction before reporting that failure. Reuse the detected outcome at
  exit and report it once with fixed text. EOF and `.quit` still check output
  before returning. Exercise early output failure with a live transaction and
  a closed output descriptor on the standalone help path.
- Process checks should exercise autocommit and explicit writes, visibility of
  pending writes, statement errors followed by commit, explicit rollback, EOF
  and `.quit` cleanup, invalid command modes, CRLF, exact and oversized limits,
  and reopen through a separate invocation. Check DOUBLE values that the old
  six-significant-digit stream format rendered identically, plus negative zero.
  The checks observe process status,
  output and the committed database through the same CLI entry point. A closed
  pipe must produce the output error and roll back the active transaction before
  a later commit can execute. A separate open checks the committed rows.
  External delivery after an operating-system write and injected allocation
  faults remain outside those checks.
