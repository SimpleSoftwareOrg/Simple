# lib/fmt/agentrow

One row of data says how an agent program is started and how it goes on with a session. A new program needs a row, no code. Pure: no I/O, no
allocation, no writable static data.

| Function | Gives |
|---|---|
| `agentrow_at` | row 0, 1, 2 and so on; `NULL` after the last |
| `agentrow_words` | the words after the program's name, for a new start or, with `go_on`, for a session |
| `agentrow_environment` | the `NAME=value` settings of the row; the list may be empty |

## Rules

- A list is words one after the other, each ended by a zero byte. `AGENTROW_LIST_MAX` bytes hold every list of every row.
- A word is fixed text with the slots `{prompt}`, `{model}`, `{settings}` and `{session}`. Any other slot is refused.
- The prompt is a fixed sentence that names the path of the brief. The task itself is never on the command line.
- A value (brief, model, settings, session) is 1 to 200 bytes of letters, digits and `. _ / : -`, and does not begin with `-`. So a value is
  never an option, a variable or a second word.
- `go_on` without a session is refused, and so is a session without `go_on`: it would start anew without a word.
- On false the buffer is as it was.

## Where the rows come from

| Row | Version | Read from |
|---|---|---|
| Claude Code | 2.1.337 | its help text and trials |
| Antigravity | 1.6.4 | the start: as in `apps/factory/image/factory-agent`; `--conversation`: its help text |
| OpenCode | 2.2.0 | the start: as in `apps/factory/image/factory-agent`; `-s`: its help text |

Tried: the six command lines of this library with the real programs, without a login, a network or a home folder of their own. Every program
took all options. Claude Code and Antigravity answered an unknown session with one result line and code 1. Not tried: going on with a session
that exists.

- Claude Code refuses `stream-json` in print mode without `--verbose`, with code 1 and nothing on standard output.
- OpenCode's help text says that `-s` makes a session that does not exist. So a wrong session is no error there.
- OpenCode's `model#variant` is refused here because of the `#`.
