# factory.run catalog

The subsystem catalog of the `run` subsystem of the `factory` system (system 1, scope 3, kinds from 12,288), #290.
Its own three entries come first; the rest are listed from the `proc` library catalog (#287) and the `clock`
library catalog. The module `run.keep` (`systems/factory_work/run/run_keep`) handles and folds them.

| Index | Entry | Fixed part | Tail | Emitted by | Used by |
|---|---|---|---|---|---|
| 0 | `run.wanted` | 64 bytes | text: `program`, `cwd`, `cred_ref`, `args`, at most 65,424 bytes | an asker | `run.keep` handles it |
| 1 | `run.refused` | 24 bytes | none | `run.keep` | the asker |
| 2 | `run.lost` | 40 bytes | none | `run.keep` | the asker; layout of `docs/factory-events.md` |
| 3 | `proc.start_wanted` | 80 bytes | the `run.wanted` tail, unchanged | `run.keep` | the process driver |
| 4 | `proc.started` | 24 bytes | none | the driver | `run.keep` folds it |
| 5 | `proc.output_stored` | 56 bytes | none | the driver | `run.keep` folds it |
| 6 | `proc.exited` | 72 bytes | none | the driver | `run.keep` folds it |
| 7 | `proc.kill_wanted` | 24 bytes | none | `run.keep` | the process driver |
| 8 | `proc.killed` | 40 bytes | none | the driver | `run.keep` folds it |
| 9 | `proc.timed_out` | 48 bytes | none | the driver | `run.keep` folds it |
| 10 | `proc.unknown` | 24 bytes | none | the driver | `run.keep` folds it |
| 11 | `proc.start_refused` | 24 bytes | none | the driver | `run.keep` folds it |
| 12 | `clock.tick` | 16 bytes | none | the clock driver | `run.keep` |
| 13 | `clock.wake` | 8 bytes | none | `run.keep` | the clock driver |
| 14 | `run.container.wanted` | 24 bytes | none | an asker (the run screen) | `run.container` handles it |
| 15 | `run.container.stop` | 8 bytes | none | an asker (the run screen) | `run.container`, `run.clone` and `run.brief` handle it |
| 16 | `run.output.wanted` | 24 bytes | none | an asker (the run screen) | `run.output` handles it |
| 17 | `run.output.window` | 48 bytes | text: the lines, at most 49,344 bytes | `run.output` | the asker |
| 18 | `run.output.indexed` | 56 bytes | none | `run.output` | `run.output` folds it |
| 19 | `run.output.dropped` | 24 bytes | none | `run.output` | `run.output` folds it |
| 20 | `run.output.read` | 88 bytes | none | `run.output` | `run.output` handles it |
| 21 | `run.screen.pressed` | 16 bytes | none | `screen.run` (screen subsystem) | `run.screen` handles and folds it |
| 22 | `io.blob_stored` | 56 bytes | none | the blob driver, for the process driver's stores and `run.brief`'s | `run.brief` handles its own (#300) |
| 23 | `run.clone.wanted` | 64 bytes | none | the run screen | `run.clone` handles and folds it |
| 24 | `run.clone.based` | 48 bytes | none | `run.clone` | `run.clone` folds it |
| 25 | `run.clone.sized` | 16 bytes | none | `run.clone` | `run.clone` folds it |
| 26 | `run.clone.failed` | 24 bytes | none | `run.clone` | `run.clone` and `run.screen` fold it |
| 27 | `run.agent.read` | 128 bytes | 28 u64 records (224 bytes) | `run.agent` | `run.agent` folds it |
| 28 | `run.agent.step` | 24 bytes | none | `run.agent` | nobody (recorded only) |
| 29 | `run.agent.tool` | 64 bytes | none | `run.agent` | nobody (recorded only) |
| 30 | `run.agent.usage` | 64 bytes | none | `run.agent` | nobody (recorded only) |
| 31 | `run.agent.ended` | 128 bytes | none | `run.agent` | `run.agent` folds it; #304 will |
| 32 | `run.brief.wanted` | 24 bytes | none | an asker (#302 will) | `run.brief` handles and folds it |
| 33 | `run.brief.based` | 48 bytes | none | `run.brief` | `run.brief` folds it |
| 34 | `run.brief.compose` | 120 bytes | none | `run.brief` (internal) | `run.brief` handles it |
| 35 | `run.brief.ready` | 96 bytes | none | `run.brief` | `run.brief` (its slot is done) |
| 36 | `run.brief.failed` | 24 bytes | none | `run.brief` | `run.brief` folds it |
| 37 | `io.blob_part` | 24 bytes | the bytes, at most 65,480 | `run.brief` | the blob driver |
| 38 | `io.blob_close` | 32 bytes | none | `run.brief` | the blob driver |
| 39 | `run.asked` | 32 bytes | none | the run screen, the run tools (#302) | `run.order` |
| 40 | `run.answered` | 24 bytes | none | the run order module (#302) | `run.ledger` |
| 41 | `run.patch.ready` | 96 bytes | text: one line per file, at most 8,192 bytes | the harvest (#303) | `run.ledger` |
| 42 | `run.patch.failed` | 16 bytes | none | the harvest (#303) | `run.ledger` |
| 43 | `run.publish.wanted` | 128 bytes | text: the title, at most 200 bytes | the run order module | `run.ledger`, `run.publish` |
| 44 | `run.published` | 56 bytes | none | the publisher | `run.ledger` |
| 45 | `run.publish.failed` | 16 bytes | none | the publisher | `run.ledger` |
| 46 | `run.pull.seen` | 24 bytes | none | the pull watcher | `run.ledger`, `run.order` |
| 47 | `run.discard.wanted` | 8 bytes | none | the run order module | `run.ledger`, `run.discard` |
| 48 | `run.discarded` | 16 bytes | none | the discarder | `run.ledger` |
| 49 | `run.issues.wanted` | 8 bytes | none | the run order module | `run.issues` |
| 50 | `run.issues.listed` | 8 bytes | text: the issue lines, at most 8,192 bytes | the issue lister | `run.issues` |
| 51 | `run.issues.failed` | 8 bytes | none | the issue lister | `run.issues` |
| 52 | `call.asked` | 32 bytes | text: the arguments | `call` | the run tools (#302 will) |
| 53 | `call.reply` | 16 bytes | text: the reply | the run tools (#302 will) | the caller |
| 54 | `declare.row` | 48 bytes | text: the declaration | `declare` | `call` |
| 55 | `run.patch.check` | 80 bytes | none | the harvest (internal) | `run.result` |
| 56 | `run.publish.found` | 56 bytes | none | the publisher (internal) | `run.publish` |
| 57 | `run.pull.merge` | 16 bytes | none | the pull watcher | `run.pull`, `run.ledger` |
| 58 | `run.show.asked` | 16 bytes | none | `screen.run` | `run.screen` handles and folds it |
| 59 | `run.show.read` | 64 bytes | none | `run.screen`, `run.tools` (internal) | the one that emitted it |
| 60 | `run.show.part` | 96 bytes | text: rows of the patch, at most 8,000 bytes | `run.screen` (internal) | `run.screen` folds it |
| 61 | `run.report.read` | 16 bytes | none | the harvest | `run.ledger` |
| 62 | `run.said.ready` | 64 bytes | none | `run.said` | `run.ledger` folds it |
| 63 | `run.said.read` | 96 bytes | none | `run.screen`, `run.tools` (internal) | `run.screen` and `run.tools` handle their own |
| 64 | `run.brief.titled` | 16 bytes | text: the issue's title, at most 200 bytes | `run.brief` | `run.ledger` keeps it |
| 65 | `run.start.asked` | 24 bytes | none | the run screen, the run tools (#302) | `run.order`, `run.tools` |
| 66 | `run.limits.set` | 16 bytes | none | `run.order` | `run.ledger` keeps them |
| 67 | `run.limits.reached` | 16 bytes | none | the module that counts the steps | `run.ledger` |
| 68 | `run.limit` | 8 bytes | none | the program, from its settings file, when it differs from the ledger | `run.ledger` keeps it |
| 69 | `run.disk.free` | 32 bytes | text: the path, at most 64 bytes | `run.disk` | `run.disk` keeps it |
| 70 | `run.disk.size` | 64 bytes | text: the name, at most 48 bytes | `run.disk` | `run.disk` keeps it |
| 71 | `run.disk.same` | 8 bytes | up to 64 u64 records (512 bytes) | `run.disk` | `run.disk` keeps it |
| 72 | `run.disk.watch` | 8 bytes | none | the program at a start, when it differs from what `run.disk` holds | `run.disk` keeps it |
| 73 | `run.again.asked` | 56 bytes | text: the note, at most 2,048 bytes | an asker (run screen or run tools) | `run.order` handles it |
| 74 | `run.follows` | 96 bytes | text: the note, at most 2,048 bytes | `run.order` | `run.ledger`, `run.clone`, `run.brief` and `run.screen` keep it |
| 75 | `run.clone.check` | 48 bytes | none | `run.clone` (internal) | `run.clone` handles it |
| 76 | `run.place.set` | 16 bytes | none | `run.order` | `run.ledger` keeps it |
| 77 | `run.project.asked` | 80 bytes | none | an asker that names a project | `run.order` handles it |
| 78 | `run.project.set` | 64 bytes | none | `run.order` | `run.ledger` keeps it |
| 79 | `run.read_over` | 224 bytes | none | nobody yet | nobody yet: what the reader of a change said |
| 80 | `run.patch.guarded` | 32 bytes | at most 2,048 bytes: one row for each protected file | `run.guard` | `run.screen` shows it beside Publish |
| 81 | `run.guard.check` | 48 bytes | none | `run.guard` (internal) | `run.guard` |
| 82 | `run.list.asked` | 16 bytes | none | a tool that asks | `run.issues` reads the list |
| 83 | `run.project.issues` | 40 bytes | at most 8,192 bytes: the rows of the list | `run.issues` | `run.issues` keeps it as `run.lists` |
| 84 | `run.list.check` | 48 bytes | none | `run.issues` (internal) | `run.issues` opens the list |

### The open issues of a project after the first (82 to 84)

`run.list.asked` asks for a fresh list of a `project`. The answer, `run.project.issues`, has a `state`: 1 the list was read (`count` rows in the
tail, as `run/listing` writes them), 2 the reading failed (`reason`, one of `RUN_WHY_*`; the rows that were known stay). `step_id` is the step that
read the list, made from the seq of the question. Question and answer are two events, because one that the same module handles and sends again
could go round for ever, and the wiring refuses that. The list of project 1 keeps its own events. The spare fields are 0.

A question gets at most one answer, written when the program has ended: *read* only after exit code 0, with no output (no open issue) or with
output that came whole and has a row that can be read. Everything else is *failed*. A question without an answer (a version from before these events ran in between) is
over with the end of its step: nothing is known, ask again. `reason` goes from 0 to 9 (`RUN_WHY_STORE`), and `count` from 0 to 2,048: the
shortest row, one digit, a tab, one character and a line break, has 4 bytes, and the tail at most 8,192. Today's list stops at 40 rows, so 40 means 40 or more.

`run.list.check` (84) names the stored output of a list, `hash` and `length` (at most 1,048,576, one stored piece), once its program ended with 0 and
wrote it in one piece. Its handler may open the output; that is why it is an event.

### The protected files of a patch (80)

`run.patch.guarded` says which files of a ready patch stand in the list of protected files (`tools/guard/files.tsv`) of the
base commit. `list_bytes` is the size of the list that was read, `files` how many files it covers, `owner_files` how many of
these need the owner; the others need two readers, and the owner when they get looser. The tail has one row for each, `owner PATH` first, then
`readers PATH`, with a line break; `rows_bytes` is its length. Rows that do not fit are left out whole and counted. `unread_files` counts the
files of the patch that were not compared, because the rows of `run.patch.ready` end at 8,192 bytes: they may be protected too. No event: the list was not read, and nobody knows whether a protected file is in the patch. `spare_count` is 0.

`run.guard.check` (81) names the stored list, `hash` and `length`, once the program that read it ended with 0 and wrote it in one piece. Its handler
may open the list; `spare_count` is 0.

### A run of a project (77 to 79)

A run without `run.project.set` belongs to project 1; so every log from before these entries keeps its meaning. A number
of an issue means something only together with the project.

- `run.project.asked` asks for a start like `run.start.asked`, with the same `call_seq`, `issue`, `wall_limit_ms`, `steps`,
  `given` and `source`. It names more: `project` from 1; `version` of its settings, 0 not known; `item`, the log number of
  the item, and the key of its step (`step_seq`, `step_cluster`, `step_epoch`: all three, or all 0); `person`; `read_run`,
  the run that is to be read; `role` 1 building, 2 reading; `program` 0 the one in the settings, 1 Claude Code,
  2 Antigravity, 3 OpenCode (the numbers of the crew catalog); `starter` 0 not known, 1 a person, 2 a script, 3 an item.
  Every number that is not known is 0. The model is the one of the settings; it has no field.
- `run.project.set` follows `run.answered` in the same step, for each start asked with entry 77, and for each retry or
  follow-up of a run that is not of project 1. Such a retry says project and role; who and for what stand with the run before.
- `run.read_over` is the answer of one reader about one change. `run_id` is the reader's own run, 0 when the reader was no
  run; `read_run` the run whose change was read. `base` is the commit the patch lies on, `head` the commit of the change
  itself, all 0 while there is none; both have `commit_bytes` (20 or 32), the rest is 0. `patch` is the SHA-256 of the
  patch, all 0 when no patch was read. `text` is the blob with the answer in the form of `lib/fmt/findingform`,
  `text_bytes` its length, `rules` the SHA-256 of the rules the reader was given. `verdict` 1 yes, 2 must be repaired,
  3 no answer; `must_fix` and `notes` count the findings, and a yes has `must_fix` 0. `person` and `program` say who read;
  `program` 0 means none or not known here.
  `reader` is 1 or 2: a change of permanent forms or of judges needs both.
- **A yes counts only for exactly what was read.** With a `head` it holds for that commit alone. With `head` 0, base and
  patch decide: it holds for a commit whose parent is that base and whose difference is that patch. When the same reader
  answers twice about the same change, the later yes or "must be repaired" counts; a later "no answer" replaces nothing.
  One "must be repaired" that counts outweighs a yes of the other reader.
- **The spare fields** are plain fields with the range 0 to 0. A later version may widen the range and give them a meaning.

An older version skips these entries and takes every run for one of project 1; it could also retry or publish one that has
ended. So a step back needs that no run of another project is left that can still be stopped, tried again or published.

### `run.wanted`

`run.wanted` is `proc.start_wanted` without `starts`, `corr_id` and `deadline_us`, plus `task_id`. Its fields and
ranges are those of `proc.start_wanted`:

| Field | Range |
|---|---|
| `wall_limit_ms` | 1 to 86,400,000 |
| `cpu_limit_ms` | 0 to 86,400,000 |
| `arg_count` | 0 to 256 |
| `program_bytes` | 1 to 64 |
| `cwd_bytes` | 0 to 256 |
| `cred_ref_bytes` | 0 to 128 |
| `args_bytes` | 0 to 64,976 |
| `stream_mask` | 0 to 3 |

### `run.refused` and `run.lost`

`run.refused` reasons: 1 `at_capacity` (ten runs are live), 2 `duplicate` (the `run_id` is still in the table).

`run.lost` reasons: 1 `restarted` (a start with no `proc.started` at `rt.started`), 2 `deadline` (no answer by the
deadline after the kill request).

All own entries but `run.output.indexed` are external, so another subsystem may fold them. `run.output.indexed`
is internal: only `run.output` folds it.

### `run.container.wanted` and `run.container.stop` (#292)

`run.container.wanted {run_id, task_id, wall_limit_ms}` asks for one container run; `run.container.stop {run_id}`
stops one. Both are handled by `run.container` (`systems/factory_work/run/run_container`), which turns them into
`run.wanted` and `proc.kill_wanted`. They were appended as entries 14 and 15.

### `run.output.*` (#293)

`run.output.wanted {run_id, first, count, stream, from_end}` asks for at most 48 lines of one stream of a run's
output, from line `first` or the last `count` lines; `run.output.window` answers with the cleaned lines in its text
tail, one per `\n`, and a `status` (0 whole, 1 cut, 2 unknown, 3 evicted, 4 missing). `run.output.indexed` records
one counted output chunk; `run.output.dropped` records a run's index (reason 1) or a stream's oldest chunk (reason
2) leaving the index. `run.output.read` is the internal second step of an answer: it repeats the request and names
the hashes of the two chunks the answer may read, because a handler may open a blob window only for a hash named
in its own record. All five are handled or folded by `run.output` (`systems/factory_work/run/run_output`). They
were appended as entries 16 to 20.

### `run.screen.pressed` and `io.blob_stored` (#294)

`run.screen.pressed {conn, button}` is a press on the run screen: button 1 is Start, 2 is Stop. The screen
subsystem's `screen.run` emits it from the stream's `ui.action`; it is external so that it may cross to this
subsystem. `io.blob_stored` is the `io` library entry: the blob driver pushes one for every output chunk the process
driver stores; modules read `proc.output_stored` instead. Both were appended as entries 21 and 22.

### The clone entries (#301)

`run.clone.wanted {run_id, task_id, wall_limit_ms, base}` asks for a run's own clone and then its container; `base`
is 40 lower-case hex, or all zero for the mirror's `HEAD`. `run.clone.based {run_id, base}` and
`run.clone.sized {run_id, bytes}` record the checked-out commit and the clone's disk use; the base is in the log
before `run.container.wanted` is. `run.clone.failed {run_id, task_id, step, reason}` ends a clone; steps 0 to 8 (last step is still 6 in the current
clone flow); reasons 1 bad, 2 taken, 3 full, 4 refused, 5 exit, 6 ended, 7 output, 8 mismatch, 9 stopped, 10 store,
11 content, 12 different, 13 pieces. They were appended as entries 23 to 26.

### The agent entries (#299)

`run.agent.read {run_id, index, records, layout, tally}` records one stdout chunk read by `run.agent`; its tail is
the scanner's state (`agent_scan`, layout 1), so the log alone rebuilds the reader. `run.agent.step`,
`run.agent.tool {.., state, name}` and `run.agent.usage {.., tokens, cost_micro}` are OpenCode's step, tool and
usage lines; `chunk` and `offset` point at the line in the stored chunk. `run.agent.ended {run_id, task_id,
exit_code, outcome, cause, signal, tally}` is the harness's outcome: 1 success, 2 failed, 3 timeout, 4 quota,
5 crashed; causes 0 none, 1 wall, 2 stopped, 3 killed, 4 lost, 5 refused, 6 auth, 7 quota, 8 provider, 9 error,
10 signal, 11 exit, 12 empty, 13 silent, 14 no answer. They were appended as entries 27 to 31.

### The brief entries (#300)

`run.brief.wanted {run_id, task_id, wall_limit_ms, issue}` asks for a run's brief from JUI issue `issue`, then its
clone. `run.brief.based {run_id, base}` records the mirror's `HEAD`, the commit the brief quotes and the clone checks
out. `run.brief.compose {run_id, issue, card, rules, base}` is internal: the hashes of `gh`'s JSON and of
`AGENTS.md`. `run.brief.ready {run_id, task_id, bytes, issue, hash, base}` says `brief.md` is in place;
`run.brief.failed {run_id, task_id, step, reason}` ends a brief: reasons 1 bad, 2 taken, 3 full, 4 refused, 5 exit,
6 ended, 7 output, 8 issue, 9 no done, 10 rules, 11 store, 12 stopped, 13 outsider, 14 pull, 15 secret,
16 unchecked. `io.blob_part` and `io.blob_close` are the `io` library
entries `run.brief` stores the brief with. They were appended as entries 32 to 38; the types are in
`run/catalog_records/run_brief_records.h`.

### The order entries (#302)

`run.asked {call_seq, run_id, issue, wall_limit_ms, verb, source}` is one order: verb 1 start, 2 stop, 3 publish,
4 discard, 5 retry, 6 issues; source 1 screen, 2 tool. Start uses `issue`, the others `run_id`, where 0 is the newest
run. `wall_limit_ms` 0 is the default, 3,600,000, which is also the maximum. `call_seq` is the seq of the `call.asked`
record, 0 from the screen. A new run's id is the seq of its `run.asked`. `run.answered` repeats the order with
`answer`: 1 taken, 2 busy, 3 unknown run, 4 wrong state, 5 bad issue, 6 refused, 7 a limit out of range, 8 a publish from the screen while
not every part of the patch counts as opened, 9 three tries already, 10 the patch is not stored as it was. `run.discard.wanted {run_id}` and
`run.discarded {run_id, reason}` remove a run's files; reason 0 is done. `run.issues.wanted {ask_seq}`,
`run.issues.listed {count, text_bytes}` and `run.issues.failed {reason}` read the open issues. The types are in
`run/catalog_records/run_order_records.h`.

Every failure reason of entries 42, 45, 48 and 51 is one of: 1 bad, 2 taken, 3 full, 4 refused, 5 exit, 6 ended,
7 output, 8 content, 9 store. Entry 45 has one more: 10 different, the commit is not the patch that was shown.

### The result entries (#303, #305 to #309)

`run.patch.ready {run_id, bytes, added, removed, files, verdict, has_report, patch, report, rows_bytes}` names the
stored patch and report. Its tail is one line per file in patch order, `<A|M|D> <added> <removed> <path>`, whole lines
only; `+x` or `-x` follows the letter when the patch changes who may execute the file (`../patch`).
Verdicts: 0 good, 1 empty, 2 malformed, 3 too many files, 4 denied path, 5 link, 6 submodule, 7 binary, 8 odd
path, 9 too large, 10 bad mode. `run.patch.failed {run_id, step, reason}` ends a harvest; its step is 0. Its reasons also have
10 a key or a login token is in the patch or in the report, 11 that could not be checked, and 12 the agent's container could not be
removed, which alone does not end the run: it is held and the removal is sent again every 30 seconds and at each start.
`run.publish.wanted {run_id, issue, patch_bytes, patch, report, base, title_bytes, has_report}` asks for a pull
request; `run.published {run_id, issue, pull, head}` and `run.publish.failed {run_id, step, reason}` (steps 0 to 11)
end it. `run.pull.seen {run_id, pull, total, passed, failed, pending, state}` is a look at its checks; states 1 open,
2 merged, 3 closed. The types are in `run/catalog_records/run_result_records.h`.

Two entries are internal second steps, because a handler may open a blob window only for a hash named in its own record
and a fold opens none. `run.patch.check {run_id, bytes, has_report, patch, report}` names the harvested patch once its
step has ended well, so that the harvest can read and judge it. `run.publish.found {run_id, pull, step, head}` keeps what
the publisher read in a step's output: the commit of the branch, the number of the pull request (0 for none), or only the
step when the commit's own diff equals the scanned patch (step 11).

`run.show.asked {run_id, part, what}` is a press on the run screen: `what` 2 asks for a part of the run's patch, counted from 0; 1 goes
back to the log, 3 asks for the agent's words, 4 opens the disk page (`run_id` and `part` are 0: that page belongs to no run, and
nothing is read for it), 5 asks for the note a follow-up was started with. `run.show.read {run_id, conn, part, bytes, hash, source, what}` is the second step, again because a handler may open
only a blob whose hash its own record names: `hash` and `bytes` are those of the run's ledger row, which are also the ones a publish
sends. `source` says who reads and answers: 1 `run.screen`, 2 `run.tools` for the call on `conn`. `run.show.part {run_id, hash, bytes,
part, parts, rows, marked, text_bytes, lines, status, what}` carries the rows for the screen (`../patch_page`); `marked` and `lines` say
which lines of the patch look like a key or a path of this machine; status 1 means that the store
has no blob with that hash and size, and then there is no text. `what` has no bound in the catalog, so that another text of a run can be
added; a reader drops what it does not know. The three were appended as entries 58 to 60.

`run.said.ready {run_id, bytes, message_bytes, commands, failed, status, message, hash}` says that a host program has taken the last message and
the commands out of the agent's stored stdout and found no model key in what it kept (`../run_said`); `hash` names the stored result. Status 2
to 4: it was not read, and nothing of it is shown (2 it failed, 3 no place for the program, 4 the factory restarted); 5: the output was too
long or cut, so counts are a least number; 6: read whole. `message`: 0
none, 1 kept, 2 hidden because it holds the key, 3 not known. `run.said.read {run_id, conn, part, bytes, hash, report, source, status, claims}` is the second
step of a press or a call that asks for these words, as `run.show.read` is for a patch, and names the report and the row's status (0 to 6; 1 is being read) and
where the claimed checks are (`claims`: 0 in no pull request, 1 a publish would put them into one, 2 a pull request was opened with them) too. Entries 62 and 63.

`run.start.asked {call_seq, issue, wall_limit_ms, steps, given, source}` is a start with its limits; `given` has bit 1 for the
wall limit and bit 2 for the steps. A limit that was not given is the default (3,600,000 ms, 150 steps); one that was given
must be in its range (at most 3,600,000 ms, 1 to 500 steps), so a 0 is refused and never becomes the default. The fields are
not bounded, because the refusal is an answer to a person. A start in `run.asked` still works and has the default steps.
`run.limits.set {run_id, wall_limit_ms, steps}` says what holds for a run, right before its brief is asked for. A log from
before it has none, and its runs have no step limit. `run.limits.reached {run_id, most, limit}` says that a run was stopped
because of a limit; limit 1 is the steps. The types are in `run/catalog_records/run_limit_records.h`.

`run.place.set {run_id, place}` says which of the four places (1 to 4) a run takes, in the step that takes its start,
beside `run.limits.set`. `run.order` sends it only for places 2 to 4: a run without one has place 1, so also every run of a log
from before it, and with one run at a time the log never holds the kind.

### The disk entries

`run.disk.free {free, size, floor, path_bytes, root, state, level}` records free space for a root path. Its text tail
holds the path (1 to 64 bytes). `root` is 0 to 7. `state` is 0 whole, 1 least by time, 2 unreadable, 3 least by depth,
or 4 gone. `level` is 0 enough, 1 warning, or 2 below the floor. A record is written when free space moved by 1 GB or
when its level or state changed.

`run.disk.size {number, bytes, rebuild_bytes, entries, newest_us, run_id, took_ms, name_bytes, root, state, label,
reason, hidden, cut}` records the size and state of one folder. Its text tail holds the name (0 to 48 bytes). `root` is
0 to 7. `state` uses the same values as `run.disk.free`, plus 5 for found but not read yet. `label` is 0 unknown,
1 garbage, 2 can be rebuilt, or 3 keep. `reason` has no bound so a later build may add values. `hidden` and `cut` are 0
or 1. `newest_us` is the newest change below the folder in microseconds since 1970-01-01 UTC, `took_ms` milliseconds,
`run_id` the run the folder belongs to or 0. Bytes and entries have no bound because they come from a program and the reader judges them. A record is written
when the folder is new, gone, changed state or label, or moved by 5 % and at least 256 MB.

`run.disk.same {records}` lists folders that were read again without meeting the rule for a new `run.disk.size` record.
Its tail holds 1 to 64 `run_disk_seen {number}` records (at most 512 bytes).

`run.disk.watch {watch}` says at a start whether the disk watch can run. It is external and consumed like `run.limit`.
Values today: 1 on, 2 off because the program is missing, 3 off because the work directory is too long.
The field `watch` has no bound in the catalog so a later build may add values; only 1 means on, and every other value means off.
A build from commit a2c86e4d6 (F500) on skips records of a kind it does not know; see `lib/rt/evhost/README.md`.
The types are in `run/catalog_records/run_disk_records.h`.

Entries 52 to 54 are library entries and keep the library's `EV_CONSUMED`: nothing in
this subsystem emits them until the run tools are wired. Entries 39 to 56 were appended together.

On merge, the catalog name `factory.run` (scope 3) and the order of these eighty entries become permanent.

`run.lock` is generated with:

```
python3 -I -B tools/evlock.py write systems/factory_work/run/catalog > systems/factory_work/run/catalog/run.lock
```

### The follow-up entries

`run.again.asked {call_seq, run_id, note_bytes, source, patch}` asks to try again from an earlier run's patch with a
note in its text tail (1 to 2,048 bytes). `source` is 1 screen or 2 tool; `patch` is the hash the asker was looking at.
It is external and consumed, like `run.start.asked`.

`run.follows {run_id, parent, patch_bytes, note_bytes, tries, base, patch}` records a follow-up run, its parent, the
patch hash and size, the base commit, `tries` (1 to 3), and the note in its text tail (1 to 2,048 bytes). It is
internal and consumed, like `run.limits.set`.

`run.clone.check {run_id, patch_bytes, patch}` is an event that `run.clone` sends itself, because a handler may
open a stored file only when its own event names the hash. It comes right before the patch is applied, as
`run.patch.check` does for the harvest. The types are in `run/catalog_records/run_follow_records.h`.
