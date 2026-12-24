# factory_work/run/publish: the texts of a pull request

A helper of the `run` subsystem (#307). Pure: no I/O, no allocation. `run.publish` stores the texts and reads the
outputs with it.

- `publish_name(card, text, cap)`: `<issue>-<run_id>-<first 8 hex of the patch hash>`. The branch is `agent/` and that name.
- `publish_title`: the issue's title, at most 200 bytes, cut at a UTF-8 border. Control bytes become spaces, a bad byte `?`.
  `#`, `@`, `[`, `]`, the colon of `://`, the dash of `GH-<digit>` and the characters that show as nothing or turn the
  reading direction (`json_utf8_hidden`; the two signs inside an emoji stay, `json_utf8_in_emoji`) are left out,
  so that the first line of the commit closes, names and links
  nothing, switches no CI off and reads as it is. A blank
  title becomes `Work on issue <n>`.
- `publish_unfinished(outcome, cause)`: the sentence for a run that did not end by itself (time limit, an order to stop,
  a restart, a failure), or `NULL`. It comes from the ledger, never from the agent's words, and stands in the body
  right before what the agent reports.
- `publish_message`: the commit message. `publish_request(card, room)`: the JSON for GitHub in `room->text`; the body stands
  in `room->body`. A body always fits: the rows hold 8,192 bytes at most and the report 8 checks. Rows and checks that are
  not in the lists are counted as `(<k> more)`.
- `publish_read_ref`, `publish_read_head`, `publish_read_number`: one exact line of `git ls-remote`, `git rev-parse` and `gh`.
- `publish_programs`: the driver row of each step.

Words of the agent stand only between `~~~` lines, as `../report` cleaned them. After the checks, when the report has a note to a
Done item, the answers to all of them follow under a line that says they are the agent's own words and not checked (`done` of
`../report`, which says what is cut and what is made literal: a letter that is not ASCII becomes `?`). The commit message does not
hold them.
