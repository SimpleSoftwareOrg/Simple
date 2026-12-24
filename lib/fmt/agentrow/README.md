# lib/fmt/agentrow

One row of data says how an agent program is started, how it goes on with a session and what the lines it prints mean. A new program needs a
row, no code. Pure: no I/O, no allocation, no writable static data.

| Function | Gives |
|---|---|
| `agentrow_at` | row 0, 1, 2 and so on; `NULL` after the last |
| `agentrow_words` | the words after the program's name, for a new start or, with `go_on`, for a session |
| `agentrow_environment` | the `NAME=value` settings of the row; the list may be empty |
| `agentrow_begin` | a reader for the output of one run; false for a row it cannot use |
| `agentrow_feed` | the next line from a piece of any size: its sign, its session, the value taken; false when the piece is used up |
| `agentrow_finish` | the last line, when it has no line break |

## Rules for the command line

- A list is words one after the other, each ended by a zero byte. `AGENTROW_LIST_MAX` bytes hold every list of every row.
- A word is fixed text with the slots `{prompt}`, `{model}`, `{settings}` and `{session}`. Any other slot is refused.
- The prompt is a fixed sentence that names the path of the brief. The task itself is never on the command line.
- A value (brief, model, settings, session) is 1 to 200 bytes of letters, digits and `. _ / : -`, and does not begin with `-`. So a value is
  never an option, a variable or a second word.
- `go_on` without a session is refused, and so is a session without `go_on`: it would start anew without a word.
- On false the buffer is as it was.

## Rules for the output

The output is one JSON object a line. A row has up to 12 marks: a sign, up to three conditions, and the path of a value to take.

```c
while (agentrow_feed(&scan, &rest, &line)) { use(line.sign, line.session, line.taken); }
```

- The signs are `WORK`, `ANSWER`, `LIMIT`, `LOGIN`, `FAILED` and `DONE`. A line has the sign of the first mark whose conditions all hold, or none.
- A path such as `result.status` has at most 4 names and 64 bytes. Nothing inside a list is looked at. A name with a dot in it, or an empty one,
  is never part of a path. When a name comes twice in an object, the last text, number, `true`, `false` or `null` counts. An object or a list
  that comes later does not clear it.
- `IS` compares the whole value, `HOLDS` finds a text in it in any case. `true`, `false` and `null` compare as these words, a number as it is written.
- A text of more than 4 KiB never matches and is not taken.
- `line.session` is empty when the line names none, or one of more than 64 bytes.
- `line.taken` says when a limit ends, as the program wrote it: a number or the whole error text. All marks of a row take from the same path.
- A line that is not JSON is counted in `scan.broken` and passed over, and so is one nested deeper than 128. A blank line is not counted.
- `line` points into the scan and holds until the next call. The scan holds 8 KiB of text and must not be moved while it reads.

| | Claude Code | Antigravity | OpenCode |
|---|---|---|---|
| Done or answer | `result`, `subtype` `success` and `is_error` false | `result.status` `SUCCESS` | `text` |
| Work | | | `tool_use` |
| Login | `assistant` with `error` `authentication_failed` | a login text in `result.error` | `error.type` `provider.auth`, or a login text in the message |
| Limit | `rate_limit_event` with status `rejected` | `quota` in `result.error` | `error.type` `provider.quota`, or `quota` or `usage limit` in the message |
| Failed | any other `result` | any other `result` | any other `error` |

The login texts are those of the factory's reader: `invalid credential`, `unauthorized`, `authentication_error`, `authentication failed`.

Claude Code, the login failure: recorded (a `system` line, the `assistant` line, then a `result` with `subtype` `success` and `is_error` true).
Its other lines: from documents. Antigravity and OpenCode: tried on 366 and 471 recorded streams. No line was counted as broken; 355 and 455
streams end with `DONE` or `ANSWER`, one with `LIMIT`, 10 and 16 with `FAILED`. No recorded login failure of these two was at hand.

- Antigravity names the session on its first line. A call that ends at once prints only a `result` line, which has it as
  `result.conversation_id`; that one is not read.
- OpenCode's `error.name` and `error.data.message` are not read: an error that says more only there is `FAILED`.
- Half of a surrogate pair in a text (`\ud83d` alone) is refused by `jpull`, so such a line counts as broken.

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
