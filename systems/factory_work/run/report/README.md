# factory_work/run/report

The pure reader of the report an agent leaves in `result.json` (#306). The bytes are the agent's, so they are hostile until
proven plain. No I/O, no allocation; the caller keeps the `report_reader`.

`report_read` takes one JSON object of at most 16,384 bytes and at most 4 levels:
`{"files_changed": [..], "checks": [{"command": "..", "result": "passed"}], "open_questions": [..]}`. Keys may come in any order,
unknown keys are skipped and missing ones are empty. `files_changed` is ignored: the files come from the patch. A result other
than `passed` and `failed` is `REPORT_OTHER`. The first 8 checks are kept, all are counted. A command is cut at 62 bytes; a byte
outside printable ASCII, a backquote, `~`, `@` and `#` become `?`. It returns false, with the report cleared, for anything that
is not one such object, for `checks` that is not an array, for broken UTF-8 and for too deep or too large input.

`done_when`, a list of `{"item": .., "answer": .., "note": ..}`, gives the counts `met`, `not_met` and `not_checked`. Any entry whose
`answer` is not exactly `met` or `not met` is not checked; a `done_when` that is not a list counts nothing.

Each entry is also written out as one line, `<n>. met: <item> -- <note>`, into `done` (`done_notes` counts the entries that have a
note: with none, nobody shows the list). The lines are the agent's words made literal: a byte outside printable ASCII, so also a
letter that is not ASCII, becomes `?`, as do a backquote, `~`, `@` and `#`; a newline is a space, `"` is `'`, `\` is `/`, and the
colon of `://` is left out, so that nothing closes an issue by address. An item or a note that `page_rows` marks as a key or a path
of this machine is replaced whole by a sentence that says so; it is looked for in the agent's text and again in what is written.

What keeps a key in a note from the public text (tried with made-up ones):

| Form | The scan stops it (the run is not publishable, and the request is not posted) | The marking withholds it |
|---|---|---|
| The model key; a present token of agy's login, whatever its form | yes, by value | by form, where it has a known one |
| `ghp_`, `github_pat_`, `xoxb-`, `AKIA`, `AIza`, a signed token (JWT), `ya29.` in their full shape | yes, by form | yes, but `ya29.` only after a `/` |
| `sk-` of no known maker, a shortened key | no | only if it looks like a key: 16 or more bytes with such a start, or 32 of mixed case and digits |
| A value after `KEY=`, `TOKEN=`, `SECRET=` or `PASSWORD=` (capitals), bare, in quotes or after a space; a quoted value of a quoted name that ends in token, secret or password, or ends in key with 16 bytes or more (a shorter value after "...key" is shown) | no | yes: this is the only guard |
| Any other `NAME=value`, `NAME = value` with a space before the sign, or `token: value` without quotes | no | no |
| A token renewed during a run, of no known form | no | only if it looks like a key |

An item has 100 bytes, a note 800 and all lines together 5,600: a text
that does not fit ends ` (cut)`, and the entries after it, and those after the twentieth, are only counted.

`report_line` writes `agent reports N checks: P passed, F failed; Q open questions`, or `agent gave no report` for NULL.
