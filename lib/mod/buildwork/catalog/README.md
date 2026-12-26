# buildwork library catalog

The `buildwork` library catalog (`EV_SCOPE_LIBRARY`): what is asked about a tree of source files, what the builds answered,
what an agent heard of it, proofs that a test can be red, and what the night found. It defines no kind numbers. Every entry
is external and consumed.

| Index | Entry | Bytes | Content |
|---|---|---|---|
| 0 | `buildwork.asked` | 256 + text, at most 8,192 | one question, or one more try of it, and its text |
| 1 | `buildwork.joined` | 24 | the same question is already being built |
| 2 | `buildwork.fit_wanted` | 32 | does this edit still fit on a newer version? |
| 3 | `buildwork.answered` | 248 + 16 a red, room for 256 | the answer to one question |
| 4 | `buildwork.cancelled` | 24 | nobody waits for this question any more |
| 5 | `buildwork.told` | 40 | an agent heard this with the answer to its call |
| 6 | `buildwork.withdrawn` | 112 | answers of one engine and image between two numbers no longer count |
| 7 | `buildwork.proof_asked` | 104 + 56 a row, 1 to 32, room for 64 | "these changes must make these tests red" |
| 8 | `buildwork.proof_answered` | 40 | the result of one row of it |
| 9 | `buildwork.night_judged` | 96 | the fresh build of the night held against the stored answers |
| 10 | `buildwork.returned` | 88 | texts came back for a question |
| 11 | `buildwork.list_taken` | 56 | a stored list is opened, to go on from it |

## Who writes and who reads

"State:" stands before modules of the system `build`; the others read the log, a state or an outlet. None of them exists yet.

| Event | Written by | Read by |
|---|---|---|
| `asked` | `editwatch` (`why` 1 to 5), `provebook` (6), `workctl` (7, 10), `nightbook` (8, 9), `buildbook` (next tries, helpers) | State: all five; `workctl`, `ask`, `checklines` |
| `joined` | `buildbook` | `buildbook`; `workctl` |
| `fit_wanted` | `editwatch` | `editwatch`; `treemove` |
| `answered` | `buildbook` | State: all five, `book_keep`; `checklines`, `buildtimes`, `resultsay`, `workctl`, `landask` |
| `cancelled` | who asked: `editwatch` (1, 2, 6), `provebook` (2, 6), `workctl` (7); `buildbook` (3, 4, 5) | State: all five; `workctl` |
| `told` | `tellbook` | `tellbook`; `wswords`, the simulation |
| `withdrawn` | `nightbook`, `workctl` for a person | `buildbook`, `tellbook`, `editwatch`, `nightbook`; `workctl` |
| `proof_asked` | `treestore` | `provebook` |
| `proof_answered` | `provebook` | `provebook`, `tellbook` |
| `night_judged` | `nightbook` | `nightbook`; `workctl`, items and notices |
| `returned` | `buildbook` | `buildbook` |
| `list_taken` | `buildbook` (`what` 1), `nightbook` (2) | the one who wrote it |

"All five" are `editwatch`, `buildbook`, `tellbook`, `provebook` and `nightbook`.

## Meaning of the fields

- **A question** has the number of its stored `asked`. `serves`, `first_try`, `with`, `repeats`, `about`, `answer` and `compared`
  are such numbers of stored records. A number of 0 is "none", a digest of zeros "not known".
- **What was asked** is `key`: tree, kind, targets, modes, engine and image, as `lib/fmt/buildask` makes it. The text of the
  question stands behind the record. A text above 8,192 bytes, that of a next try and that of a part in a blob has
  `question_bytes` 0; `question` is its digest in each case.
- `why` says who asked and for what: 1 changed folders, 2 their parents, 3 on the latest version, 4 done, 5 was it red before,
  6 a proof, 7 landing, 8 night, 9 the night differs, 10 a person.
- `helps` 1 asks for the list of required checks, 2 for one part of a question that is too long. `serves` is then the question
  they help. A helper is told to nobody.
- `work` is the number of what is built, without the tree: two agents who ask for the same targets have the same one.
- `targets` counts names times modes. `not_machines` has one bit for each host; bit 0 is never set.
- `made` in `answered`: 1 now, 2 out of the book (`repeats` names the first answer), 3 joined from parts, 4 nobody answered.
- **The three times** of `answered` are milliseconds in a u32. For an answer joined from parts, "the engine starts" is the start of the first part.

  | Field | From | To | 0 | All ones |
  |---|---|---|---|---|
  | `waited_ms` | the question | the engine starts | it did not wait | not known; always so out of the book and when nobody answered |
  | `first_red_ms` | the engine starts | the first red | **no red**; also out of the book and when nobody answered, because nothing ran | there is a red, its time is not known |
  | `ended_ms` | the engine starts | the end of the build | under 1; also out of the book and when nobody answered | not known |

  A red without a time has all ones, never 0, or it would be missing from "first red within 20 s". The reader refuses a RED with `made` 1
  and 0. A red in the first millisecond is written as 1.
- `tries` is 0 when nothing was sent.
- `person` is a number of another list, that of the people. It is shown, never compared, and gives no right.
- **Fresh questions never join.** `fresh` 1 asks for a build of its own, so the same one sent twice is two builds.
- **More reds than fit:** `red` counts all, `reds` counts the rows behind the record, at most 64 today. `red` 65 with 64 rows says
  that one is missing; `details` has the whole list. `buildwork_count_reds` sets both.
- **The number of a name** in a red and in a proof is `nameno_check` of `project:name`, at most 160 bytes, for a target
  `simple:lib/ds/x:x_test`, for a rule of the house `simple:check:structure`. `buildwork_check_number` makes it.
- `withdrawn` names a range of numbers. `last` is before the record itself, so an answer that comes later counts again.
- `spare` is 0. A later version can use it, and old records then say 0.

## Codes that are not known

The codes of `answered`, `lib/fmt/buildask` and the judges can grow. So their ranges go to 255, a record with a new code can be stored
and read, and **a new code is never good**: `buildwork_verdict_shown` gives GREEN only when each code is known and the record
is sound; a GREEN has no rows, so it needs only the fields. Else it gives `BUILDWORK_NOT_KNOWN`. A red, a doubt or a fault stays what it says.

## The reader (`buildwork_read.h`, target `:read`)

`lib/rt/evcat` checks lengths and ranges. It cannot check one field against another, so each event but `fit_wanted` has a function
`buildwork_*_sound`. A writer asks it before it writes, and a reader before it believes. Among others it refuses:

- GREEN with a red, with a required check that is not covered, with a reason or a fault, without a level or class of an engine, and for
  landing from the quick engine;
- a RED that was made now with `first_red_ms` 0;
- an answer out of the book that ran something, and an answer by nobody that says something about checks;
- a fresh answer with stored results, but for two cases. Made now, it can have the reasons that `lib/fmt/buildask` gives before it looks at the
  store (1 to 5, 9), or just that (13). Joined from parts, it adds up what they had, and only a GREEN must have none;
- a question whose `why` does not fit its kind, use, workspace, version compared with, night or helper;
- a red that stands twice with the same status, and a list of reds whose length is not that of `reds`;
- a proof without one of the answers it rests on, and a night that compared nothing but says "same".

`buildwork_text_fits` holds the text of a question against the record. It cannot compare `project`: the text has a name and the
record a number. `against` is only compared as "there or not", because the text has a digest and the record a version.

For `withdrawn` the function needs the number of the record. A writer does not know it yet and gives one above the last it knows.

## What is written on what

`evplan` refuses an application in which a kind can lead back to itself through handlers. The systems `tree` and `build` run as one,
so this table is one promise of both, also for `lib/mod/worktree`. The number is the most in one call. All else is an input:
`worktree` from its driver, `proof_asked`, and `asked`, `withdrawn` and `cancelled` of `workctl`.

| On | Handler | Writes |
|---|---|---|
| `clock.tick` | `wsbook` | `scope_changed` 32, `quiet` 64, `clock.wake` 1 |
| `clock.tick` | `editwatch` | `asked` 4, `fit_wanted` 8, `clock.wake` 1 |
| `clock.tick` | `buildbook` | `asked` 4, `list_taken` 1, `answered` 4, `cancelled` 8, `planwork.work_withdrawn` 64, `io.blob_part` 4, `io.blob_close` 1, `clock.wake` 1 |
| `clock.tick` | `tellbook` | `told` 32, `clock.wake` 1 |
| `clock.tick` | `provebook` | `cancelled` 64, `proof_answered` 64, `clock.wake` 1 |
| `clock.tick` | `nightbook` | `asked` 1, `list_taken` 1, `night_judged` 1, `clock.wake` 1 |
| `rt.started` | `nightbook` | `night_judged` 1, `clock.wake` 1 |
| `worktree.opened` | `wsbook` | `scope_changed` 1, `closed` 1, `clock.wake` 1 |
| `worktree.scope_asked` | `wsbook` | `scope_changed` 33, `closed` 1, `clock.wake` 1 |
| `worktree.called` | `wsbook` | `quiet` 1, `clock.wake` 1 |
| `worktree.called` | `tellbook` | `told` 32 |
| `worktree.edited`, `worktree.row_said`, `worktree.moved` | `wsedit` | `edit_judged` 1 |
| `worktree.edit_judged` | `editwatch` | `cancelled` 8, `clock.wake` 1 |
| `worktree.done_said` | `editwatch` | `fit_wanted` 1, `asked` 1, `cancelled` 8 |
| `worktree.line_seen` | `editwatch` | `fit_wanted` 8, `clock.wake` 1 |
| `worktree.fitted` | `editwatch` | `asked` 1 |
| `worktree.fitted` | `tellbook` | `told` 1 |
| `worktree.closed` | `wsbook` | `scope_changed` 32, `quiet` 1, `clock.wake` 1 |
| `worktree.closed`, `worktree.stopped` | `editwatch` | `cancelled` 8 |
| `worktree.closed`, `worktree.stopped` | `provebook` | `cancelled` 64, `proof_answered` 64, `clock.wake` 1 |
| `proof_asked` | `provebook` | `asked` 33, `proof_answered` 32 |
| `asked` | `buildbook` | `joined` 1, `answered` 1, `cancelled` 1, `planwork.job_shared` 1, `io.blob_part` 4, `io.blob_close` 1, `clock.wake` 1 |
| `io.blob_stored` | `buildbook` | `asked` 1, `planwork.work_asked` 1 |
| `planwork.work_answered` | `buildbook` | `returned` 1, `asked` 1, `answered` 1 |
| `returned` | `buildbook` | `asked` 1, `answered` 1 |
| `list_taken` | `buildbook` | `asked` 3, `io.blob_part` 12, `io.blob_close` 3 |
| `list_taken` | `nightbook` | `asked` 1, `io.blob_part` 1, `io.blob_close` 1 |
| `answered` | `editwatch` | `fit_wanted` 1, `clock.wake` 1 |
| `answered` | `buildbook` | `clock.wake` 1 |
| `answered` | `tellbook` | `told` 16 |
| `answered` | `provebook` | `proof_answered` 32 |
| `answered` | `nightbook` | `night_judged` 1, `withdrawn` 2, `clock.wake` 1 |
| `cancelled` | `buildbook` | `planwork.work_withdrawn` 1, `clock.wake` 1 |
| `cancelled` | `provebook` | `proof_answered` 32 |
| `withdrawn` | `buildbook` | `planwork.work_withdrawn` 64, `clock.wake` 1 |
| `withdrawn` | `editwatch` | `clock.wake` 1 |
| `proof_answered` | `tellbook` | `told` 1 |

- `asked` is written only on an input, on `returned` or on `list_taken`. What would follow from an `asked`, `answered`, `cancelled`
  or `withdrawn` and be of the same kind waits as state for the next `clock.tick`.
- On `scope_changed`, `quiet` and `edit_judged` nobody writes a kind of `worktree`.

The table is a plan until the handlers exist. No test here holds it.

## The books (`buildbook_book.h`, `tellbook_book.h`)

Two targets, `:buildbook_book` and `:tellbook_book`, for the states that other modules read. They are empty: the function
`*_book_filled` says so. The modules fill them, so that nobody has to change this BUCK file at the same time.

## Files

`buildwork.lock` is made by `python3 -I -B tools/evlock.py write lib/mod/buildwork/catalog`.

| Test | Holds |
|---|---|
| `buildwork_lock_test` | the lock against the catalog |
| `buildwork_rows_test` | every row, size and range; `spare` is a plain field that can grow |
| `buildwork_codes_test` | the codes against those of `lib/fmt/buildask` |
| `buildwork_payload_test` | the smallest and largest record of each entry, each range at its edges and one beyond |
| `buildwork_read_asked_test`, `_answered_test`, `_other_test` | both sides of each rule of the reader |
| `buildwork_read_text_test` | text against fields, `work`, names and their numbers, and what the real judge says of a fresh build |
| `buildwork_stories_test` | 410 records of 18 stories in `tests/buildwork_stories.txt`: ranges and rules |
| `buildwork_read_fuzz` | changed and free records: no reader leaves its bytes, no wrong GREEN |
