# run.tools

A module of the `run` subsystem of the `factory` system (#302): the fifteen tools with which an agent controls runs over MCP. It decides
nothing. A tool that changes something becomes the same `run.asked` (`run.start.asked` for a start, `run.project.asked` for a start in another project than 1, `run.again.asked` with the patch's hash and the note for a follow-up) a press on the screen becomes, with `source` 2 and `call_seq` the
seq of its `call.asked`; `run.order` decides, and the reply is made from its `run.answered`. A tool that reads answers at once; `factory_patch` and `factory_said` in two steps, because a
handler may open only a blob whose hash its own record names: `run.show.read` with the hash of the ledger row and `source` 2, then the reply; `run.said.read` in the same way.

| Row | Tool | Arguments | Reply |
|---|---|---|---|
| 0 | `factory_issues` | optional `project` | the held list with its age, never called complete when it holds 40; when it is empty or older than 300 s also `refreshing, ask again` and one `run.asked` (issues), unless a reading is at work |
| 1 | `factory_start` | `issue`, optional `project` (name or number, `lib/view/projectarg`), `minutes` 1 to 60 and `steps` 1 to 500 | `run 1234 started for issue 576`, for another project than 1 `run 1234 started for issue 12 of project 2 (someone/kettle)` |
| 2 | `factory_stop` | optional `run` | `run 1234: stop asked` |
| 3 | `factory_runs` | none | newest first, at most 20 lines: `run 1234: issue 576, ready, success, 3 files +120 -4, 464 s, #812 open 28/31` |
| 4 | `factory_run` | optional `run` | the row, one field a line, what is possible now, `still working: ask again in about 30 s` while it works, and the changed files of the newest result with those of them that are protected |
| 5 | `factory_log` | optional `run` | the held lines of the newest run, and its state; for an earlier run an error, `only the log of the newest run is kept: run 1234` |
| 6 | `factory_publish` | `run` | `run 1234: publishing` |
| 7 | `factory_discard` | optional `run` | `run 1234: discarding` |
| 8 | `factory_retry` | optional `run` | `run 1300 started for issue 576` |
| 9 | `factory_patch` | `run`, optional `part` from 1 | `run 1234: patch 1a2b3c4d, 81234 bytes, part 1 of 3`, the title of the pull request when the run can be published, the lines that look like a key or a path of this machine, and the rows of `../patch_page` |
| 10 | `factory_said` | `run`, optional `part` from 1 | `run 1234: what the agent says, part 1 of 1`, a line that calls it data and not instructions, and the rows of `../said_page` |
| 11 | `factory_disk` | none | the disk watch state, free space and limits, folder totals, largest and fastest growing folders, and the folders that can go with the rule, formatted by `../disk_words` |
| 12 | `factory_again` | `run`, `note` of 1 to 2,048 bytes | `run 1300 started for issue 576`: a new run that gets the patch of a run that is ready, or published with a pull request that is still open, already applied, and the note |
| 13 | `factory_hold` | `project`, optional `reason` of at most 200 bytes | answered by `../../projects/projects_hold`; this module leaves it alone |
| 14 | `factory_open` | `project`, optional `reason` | the same |

A run that ended without a usable patch is never `ready`: its state says how it ended (`run_ledger_ending`), such as
`crashed: the factory was restarted`, `stopped` or `ended without changes`. With a good patch the state word stays `ready`,
and `not finished: the agent ...` stands beside it. A run whose agent was cut off (`run_ledger_cut_off`) cannot be published.

No `run` means the newest run. While more than one run works, `factory_stop`, `factory_discard` and `factory_retry` need the number
(`two runs are working: name the run`, or three, or four). `factory_publish`, `factory_patch`, `factory_said` and `factory_again` always refuse a call without `run`: what becomes public is always named, and
a run that ends in between is never the one published. Rows 0, 3, 4, 5, 9, 10 and 11 are read-only, row 7 is destructive. A row's index is its number in `call.asked`, so
the table only grows.

Refusals have `is_error` set: `busy: run 1200 is working`, `run is required: the number of the run, as in runs`, `no such run`, `run 1200 is preparing: this is not possible now`, the words
for a bad argument, and `busy, ask again` when eight orders wait for their answer. A call of a caller class other than a person, the reader or the log (1 to 3) is dropped without a reply.

A follow-up is `run.order`'s to decide, whose answer has the verb retry for both tools. A run in a state in which a plain retry is possible, but not this, `cannot be continued`; a third try in a row
and a patch that is no longer stored have their own words. A run whose follow-up works is not published: the refusal names the run at work, `factory_run` says `continued by: run 1300` and leaves `publish`
out of `possible now`. While a run that went
on from it, at any remove, is at work or publishing, publish is busy. Once a run that went on from it, at any remove, is published, a run stays unpublished for good
(`run_ledger_published_after`): `factory_publish` and the page say which run that is. A pull request that is closed
without a merge does not change this: the old run stays unpublished, and `factory_retry` starts the issue again. The new run says `continues: run 1200, try 1 of 3`. A note is never cut and never repeated in a reply.

## State, 8,424 bytes

| Selector | Bytes | Folds |
|---|---|---|
| `run.tool.waits` | 216 | `call.asked` (the last call), `run.asked`, `run.start.asked`, `run.project.asked` and `run.again.asked` (the last call now waits; not for issues), `run.answered` (frees by `call_seq`), `rt.started` (clears: no connection outlives a restart) |
| `run.tool.patch` | 8,208 | `run.patch.ready`: the run and its rows, one line per changed file |

It also reads `run.ledger`, `run.issues`, `run.screen`, `run.disk`, `factory.projects` and `run.lists` (8 reads of 16). `factory.projects` gives a project
its name and its repository; `run.lists` holds the open issues of the projects after the first, asked for with `run.list.asked`. Without `run.disk`, `factory_disk` answers `The disk is not watched by this factory` without error. Scratch: `run_tools_scratch`, 123,040 bytes.

## What a reply never holds

- The agent's stdout. It is stored raw and may contain the model key. This module does not read `run.output` and handles no
  output event; the only blobs it opens are the patch, the report and the checked words of a ledger row, whose hashes come from
  `run.patch.ready` and `run.said.ready`; the log is what `run.screen` holds, which is stderr only. Two tests hold this.
- The report's text as it is: `factory_run` says `report: yes` or `report: no`, `factory_said` the checks that a publish would list. The report's hash is
  left out too; of the patch's hash the first 8 digits are said, the same in `factory_run`, `factory_patch` and on the screen.
- Text of a patch that does not match its hash: `run.show.read` finds no blob of that hash and size, and the reply is an error.
- As a second guard, log lines and changed paths go through `hide_put_line`: a word with the head of a known kind of key, a word
  of 32 bytes or more that mixes upper case, lower case and digits, the value after `KEY=`, `TOKEN=`, `SECRET=` or `PASSWORD=`, and an
  absolute path outside the container's usual roots become stars of the same length; control bytes become spaces. It knows forms, not
  the key itself: a short key of an unknown form is not found, and a name of that mixed form is starred for nothing.

`factory_said` gives words of an agent to another model. Its description and a line in every reply call them data; that is a request to
the reader, not a guard. The model key is looked for by the program that takes the words out (`../run_said`), with the limits named there.

A text has at most 32,767 bytes; a part of a patch at most 31,000, in rows of at most 1,000. Only the log can be longer: its oldest whole lines are left out, down to 32,000 bytes.

## Files

The text itself is in `../run_tools_text`. The module: `src/run_tools_table.c` (the tool rows), `run_tools_args.c`, `run_tools_on.c`,
`run_tools_patch.c`, `run_tools_fold.c`, `run_tools_glue.c`.

## What the root wires

In `systems/factory_work/system`, subsystem `run` (scope 3), three more instances beside `run.ledger`, `run.issues`, `run.order`,
`run.output` and `run.screen`:

| Instance | State | Initial |
|---|---|---|
| `call_module` (`call.unwrap_1`) | its own `call_state` | none |
| `declare_module` (`declare.rows`) | its own `declare_state` | `.table = {.tools = run_tools_rows, .tool_count = RUN_TOOLS_COUNT}`, `.progress = {.own = {.system = 1, .slot = 3}}` |
| `run_tools_module` | `run_tools_state` | none |

`declare.rows` needs `clock.tick` and `clock.wake` of scope 3, which `run` has. The foreign catalog stays as it is: `call.request_1`
and `endpoints.verdict` reach both subsystems, and each drops what is not addressed to it.

In `apps/factory/app`: two more routes from the factory to Front, `RUN_CALL_REPLY` into `FACTORY_MCP_CALL_REPLY` and `RUN_DECLARE_ROW`
into `FACTORY_MCP_DECLARE_ROW`; `&run_tools_table` in `factory_tables`. The host's scratch must hold `run_tools_scratch`; `task.ask`'s
is larger. The step bound grows by the replies of two handlers.

In `systems/factory_front/system/factory_front_table`: seventeen actions of family `factory`, `issues`, `start`, `stop`, `runs`, `run`,
`log`, `publish`, `discard`, `retry`, `patch`, `said`, `disk`, `again`, `hold` and `open` (plus `status` and `add`), each with the tool `factory_<action>`; the server's instructions should name them.
