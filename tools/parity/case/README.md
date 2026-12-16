# tools/parity/case: cases and transcripts

A **case** is one scripted session: calls, clock moves, crashes and the answers of outside services. `tools/parity/new`
plays it on the whole application and writes a **transcript**. This package holds the case format and its parser, the
transcript line writer, and captures with `$NAME` substitution. Origin: the T600a row of `plan/wave5/port.md` 11.1,
sections 6.1 and 6.4.

Everything is pure: the caller gives the bytes and the storage, nothing is read or allocated.

## Interface

| Declaration | What it does |
|---|---|
| `case_read(file, bytes, why)` | Reads a case into `file` (caller storage, about 1.5 MB). `CASE_OK`; `CASE_E_ARG` (NULL `file` or `why`, NULL bytes with a length; nothing touched); `CASE_E_TOO_LARGE` (over 1,048,576 bytes); `CASE_E_INVALID` (a refused line). A refusal appends its text to `why` and leaves `file` with no step, no capture name and no text |
| `case_text(file, span)` | The bytes of a span of `file`, decoded; `{NULL, 0}` for a span outside the text |
| `case_values_clear(values)` | Empties every captured value |
| `case_capture_take(file, index, reply, values)` | Runs capture step `index` (0-based) on `reply`: true and the value set, or false and the value emptied. False without a change for a step that is not a capture |
| `case_substitute(file, values, span, out)` | Appends the span with every `$NAME` replaced by its value, `$$` by `$`; false on overflow of `out` or an unknown name |
| `case_put_head(out, id)` | Appends the transcript's first line, `case <id>` |
| `case_put_line(out, step, is_error, text)` | Appends one transcript line, `<step> <0 or 1> <escaped text>` |
| `case_put_escaped(out, text)` | Appends `text` escaped as a transcript escapes it |

Every span of a read case points into the case's own decoded text (`file->text`), so the input bytes may be freed.
Steps past `step_count` are unspecified.

## The case format

One statement per line; a line ends with LF (the last may lack it). Empty lines and lines that start with `#` are
skipped. A line holding NUL or CR is refused. Words are separated by exactly one space; no line ends with a space
(the arguments of `call` excepted, which are taken as they are).

| Line | Meaning |
|---|---|
| `case <id>` | the first statement, exactly once; id 1 to 64 bytes of `A-Z a-z 0-9 _ . -` |
| `at <seconds>` / `at +<seconds>` | sets the case clock (Unix seconds, 0 to 253,402,300,799), or moves it forward; the clock may be set back; not a step |
| `call <credential> <form> <arguments>` | an MCP `tools/call` |
| `tools/list [<credential>]` | the MCP `tools/list` request; no credential is `-` |
| `initialize [<credential>]` | the MCP `initialize` request |
| `ticks <n>` | `n` clock ticks, 1 to 86,400, one a second: the clock moves `n` seconds |
| `answer <service> <operation> <status> <body>` | a scripted outside answer: service and operation 1 to 64 bytes of `a-z 0-9 _ . -` (starting with a letter or digit), status 100 to 599, body `-` (none) or a relative path of at most 255 bytes of `A-Z a-z 0-9 _ . - /` with no empty, `.` or `..` part, read from the case file's directory |
| `crash` | the server dies and starts again on what it stored |
| `capture <NAME> <before> <after>` | takes a value from the last reply into `$NAME` |

Every statement but `case` and `at` is a **step**; steps are numbered from 1 in file order, at most 4,096. Each step
keeps its source line and its **time**: the clock when the step starts. A step before the first `at` is refused.

**Credential:** `-` (no identity header), `token:<name>` (the fixture token of `tools/parity/keys` named by an email
or a label, at most 512 bytes), or `raw:<text>` (the header's exact text; `raw:""` is a present, empty header).

**Form:** `<family>.<action>` (`people.list`) or an old tool name (`list_people`); each name 1 to 64 bytes of
`a-z 0-9 _` starting with a letter.

**Arguments:** the rest of the line, byte for byte, at least one byte and not starting with a space; they need not
be JSON (a sweep sends broken JSON on purpose) and cannot hold LF, CR or NUL. `$NAME` (`A-Z` then `A-Z 0-9 _`, at
most 32 bytes in all) is replaced by a captured value at run time, and must be captured by an earlier step or the
line is refused; `$$` is a `$`; a `$` followed by anything else is itself.

**Words** (token names, raw texts, the texts of a capture) are bare (bytes above space, no `"`, no `\`, not DEL) or
quoted: `"..."` with the escapes `\\`, `\"`, `\n`, `\r`, `\t` and `\xHH`; a control byte inside quotes must be
escaped.

**Capture:** NAME is `A-Z` then `A-Z 0-9 _`, 1 to 32 bytes; at most 64 names per case; the same name may be captured
again. `before` may be empty (`""`), `after` may not. A capture needs an earlier reply step (`call`, `tools/list`,
`initialize`); the runner hands it the text of the last one. The value is the first non-empty run of at most 256
bytes, with no LF, that follows an occurrence of `before` (taken from the left; an empty `before` matches only at the
start of the reply) and is directly followed by `after`; for one occurrence the shortest such run is taken. So
`capture ID "person " ": Bob;"` finds the id of Bob's line, and `capture N "" " "` the first word of the reply. A
capture that finds nothing empties its name.

Example:

```
case people-add
at 1767225600
call token:a@example.com people.add {"name":"Ann Example","email":"ann@example.com"}
capture P_ID "person " ":"
call - list_people {}
ticks 60
crash
call raw:garbage people.update {"person":$P_ID,"name":"Ann B"}
```

## Refusals

The first refused line wins; the text is `line <n>: <reason>` with lines counted from 1, blank and comment lines
included. Whole-file texts: `the case is larger than 1048576 bytes`, `the case has no case line`, `the case has no
step`. Every reason is a fixed text, but for an unknown `$NAME`, which names it. The texts are pinned in
`tests/case_refusal_test.c`.

## Transcripts

A transcript is the first line `case <id>` and then one line per step, in step order, ended by LF:
`<step> <flag> <text>` with the flag `1` when the answer is an error (`isError`, or a JSON-RPC error) and `0`
otherwise. The runners write it with `case_put_head` and `case_put_line` and fill it as follows:

| Step | Flag and text |
|---|---|
| `call` | `isError` and the reply text |
| `tools/list`, `initialize` | `0` and the result as the runner prints it, `1` for an error answer |
| `capture` | `0` and the value, or `1` and an empty text when nothing was found |
| `ticks`, `answer`, `crash` | `0` and an empty text |

The text is escaped: `\` as `\\`, LF as `\n`, CR as `\r`, TAB as `\t`, every other byte below 0x20 and 0x7F as
`\xHH` (lower case); every other byte, UTF-8 included, is written as it is. So a transcript line never holds a
control byte and the same reply always gives the same bytes.

## Limits

Case 1,048,576 bytes and 4,096 steps; ids, family, action, tool, service and operation names 64 bytes; token names
512 bytes; body paths 255 bytes; 64 capture names of 32 bytes, values of 256 bytes; ticks 86,400 a step; times up to
253,402,300,799.

## Proof

- `case_read_test`: every step kind, times, credentials and forms, quoted words, captures, comments, the largest
  case.
- `case_refusal_test`: every refusal text with its line number, the limits, NULL arguments.
- `case_capture_test`: capture rules, the 256-byte value, captures again, substitution and its failures.
- `case_transcript_test`: the line format, stability, every byte value, overflow.
- `case_read_fuzz`: `case_read` on any bytes and on any bytes after a valid case, checking every span, kind, time and
  limit, running every capture and substitution, and writing the transcript, which must hold its head and one
  well-formed line per step.

## Layout

`case.h`: the interface. `src/case_read.c`: lines and keywords.
`src/case_words.c`: separators, bare and quoted words, the text arena, steps. `src/case_names.c`: the name rules.
`src/case_call.c`: `call`, credentials, forms, `tools/list`, `initialize`. `src/case_steps.c`: `case`, `at`, `ticks`,
`answer`, `crash`, `capture`. `src/case_capture.c`: captures and substitution. `src/case_transcript.c`: transcript
lines. `tests/casekit.*`: the test kit.
