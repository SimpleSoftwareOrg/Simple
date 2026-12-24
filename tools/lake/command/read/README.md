# tools/lake/command/read

Turns transcript lines of Claude Code into **rows**: which shell command started, moved to the background, ended or was stopped.
Pure: no files, no clock. No text of a command or answer and no folder is kept, only its kind, a digest and a length.

`command-rows [--pass NAME]...` reads transcript lines from standard input and writes rows to standard output. At its end it writes one
line to standard error: `lines N rows N malformed N too-long N without-digest N`. `NAME` is a program to pass over, see `../kind`.

## Row

Columns with tabs between them. Unknown is an empty column, never 0.

`phase id time_ms session agent background kind digest size exit task`

| Phase | Written for | Columns besides id, time, session and agent |
|---|---|---|
| `start` | a call of the tool `Bash` | `background` (1: it was asked for), `kind`, `digest` and `size` of the command |
| `moved` | a result with the sentence that names a background task, see below | `task` |
| `end` | any other result | `exit`, `digest` and `size` of the answer |
| `end` | a notice about a background task | `exit` |
| `stop` | a call of the tool `TaskStop` | `task`; `id` is that of this call, and its own `end` says whether the stop worked |

- Calls count in lines of type `assistant`, results in lines of type `user`, notices in lines of type `user` or `queue-operation`.
- A notice must stand at the beginning of the text and name a call and a state. One without a state ends nothing.
- The sentence counts at the beginning of the answer, or after some output as its last line. A line `Session cwd remains ...` may
  follow it. Elsewhere, or in a result with an error, it moves nothing.
- `exit`: the stated number; `0` for a result without error; `error` for an error without a number; empty for a notice that states none.
- `digest`: the first 8 bytes of SHA-256 over the ASCII letters and digits, over all text parts in their order; `size`: their number.
  It is empty, and counted, when a text is too long or a part is no text. **Two empty digests are never the same.**
- A result does not name its tool. So ends of other tools come out too; the reader drops those without a `start`.
- An id, session, agent or task that is not `[A-Za-z0-9_-]{1,64}` is unknown. Without an id there is no row.
- The same row can come twice, because sessions copy lines. The first of each phase and id counts.

## Limits

| What | Number | Over it |
|---|---:|---|
| Line | 8 MiB | no row, `too-long` |
| Rows of one line | 64 KiB | no row, `too-long` |
| Text of a command or answer | 64 KiB | kind `?`, empty digest, `without-digest` |

A line that is not whole and valid JSON gives no row and counts as `malformed`. `command_rows` (about 9 MB) is the caller's memory.
Exit codes of the program: 0 done, 1 usage, 2 the input cannot be read, 6 the output cannot be written.

## Tests

`command_start_test`, `command_end_test`: exact rows. `command_private_test`: digests, limits, marker words in no row.
`command_rows_test`: cutting into lines. `command_read_fuzz`: a row has eleven columns, a cut line gives none.
