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

`report_line` writes `agent reports N checks: P passed, F failed; Q open questions`, or `agent gave no report` for NULL.
