# run.ledger

The run ledger of the `run` subsystem of the `factory` system (#303). It is pure: no I/O, no allocation, no handlers,
no reads, no emits, no scratch and no clock. Its one selector is `run.ledger` (offset of `book`, 31,768 bytes), a
`run_ledger_book` of 64 rows, oldest first, plus `used` and `evicted`.

| Part | Content |
|---|---|
| module name | `run.ledger`; descriptor `run_ledger_module` |
| handles | none |
| emits | none |
| folds | `io.blob_close`, `run.limit`, `run.answered`, `run.follows`, `run.limits.set`, `run.place.set`, `run.project.set`, `run.limits.reached`, `run.brief.wanted`, `run.brief.titled`, `run.clone.based`, `proc.started`, `run.brief.failed`, `run.clone.failed`, `run.refused`, `run.agent.usage`, `run.agent.ended`, `run.patch.ready`, `run.report.read`, `run.patch.failed`, `run.publish.wanted`, `run.published`, `run.publish.failed`, `run.pull.seen`, `run.pull.merge`, `run.said.ready`, `run.discard.wanted`, `run.discarded` |
| state | `run_ledger_book`, 31,768 bytes: `used`, `evicted`, `limit` (runs at once, from `run.limit`), 64 rows of 496 bytes |
| scratch | none |

## A row

`run_ledger_row` is 496 bytes: the run id, the ask, start and end times, the five token counters, cost, parent run id, the issue,
wall limit, patch counters and hash, pull and its state, exit code, test totals, phase, outcome, cause, stage, reason,
verdict, report flag, base and report hash, whether the pull conflicts with main, whether a person asked for the discard, the counts of
the agent's Done-when answers, follow-up tries, who started it (`source`, a window or the tool), the issue's title at Start
(`title_bytes`, at most 200 bytes), and in 40 bytes what is known of the agent's words (`said`: size and hash of the stored
text, commands, failed ones, status, message).

The phases are free (0), preparing (1), running (2), harvesting (3), ready (4), publishing (5), published (6), failed
(7), discarding (8) and discarded (9). The stages are none (0), brief (1), clone (2), run (3), harvest (4), publish (5)
and discard (6). Reasons in the new failure events are 1 bad, 2 taken, 3 full, 4 refused, 5 exit, 6 ended, 7 output,
8 content and 9 store.

## Folds

An event for an unknown run id changes nothing, except `run.answered` with answer 1 (`taken`) and verb 1 (`start`) or
5 (`retry`), which adds a new last row for the event's run id when that id is not yet in the book. `run.asked` is not
folded. Every fold in a phase the row is not in changes nothing.

| Kind | In phase | Effect |
|---|---|---|
| `run.answered` (40), taken, start or retry | id unknown | new last row: `run_id`, `issue`, phase 1, `asked_us = head->time_us` |
| `run.follows` | 1 | `parent`, `tries` |
| `run.limits.set` | 1 | `step_limit`; 0 in a run started before there was one |
| `run.place.set` | 1 | `place`; 0, as in every row without one, is place 1 |
| `run.project.set` | 1 | `project`; 0, as in every row without one, is project 1 |
| `run.limits.reached`, steps | 1, 2 | `halt` 1, when it was 0 |
| `run.answered` (40), taken, stop | 1, 2 | `halt` 2, when it was 0: the first one to stop a run is named |
| `run.brief.wanted` | 1 | `wall_limit_ms` |
| `run.clone.based` | 1 | `base` |
| `run.brief.titled` | 1 | `title_bytes`, `title` |
| `proc.started` | 1 | phase 2, `started_us` for the row's own run id; a harvest step that starts while the run is collecting drops the reason its harvest failed |
| `run.brief.failed`, `run.clone.failed` | 1 | phase 7, stage 1 or 2, `reason`, `ended_us` |
| `run.agent.usage` | 1, 2 | add `tokens[i]`, and `cost_micro` when `has_cost`; saturate at `UINT64_MAX` |
| `run.agent.ended` | 1, 2 | `outcome`, `cause`, `exit_code`, `ended_us`, phase 3 |
| `run.patch.ready` | 3 | `patch_bytes`, `files`, `added`, `removed`, `patch`, `report`, `verdict`, `has_report`, phase 4 |
| `run.report.read` | 4 | `met`, `not_met`, `not_checked`: the agent's own answers to the Done-when items; all 0 without answers |
| `run.patch.failed` | 3 | phase 7, stage 4, `reason` |
| `run.publish.wanted` | 4 | phase 5, stage 0, reason 0 |
| `run.published` | 5 | phase 6, `pull`, `pull_state` 1 |
| `run.publish.failed` | 5 | phase 4, stage 5, `reason`; `refused` is that reason when it is final (13), else 0: it may be published again |
| `run.pull.seen` | any, same `pull` | `total`, `passed`, `failed`, `pull_state` |
| `run.pull.merge` | any, same `pull` | `merge` 1 clear or 2 conflicts with main; 3, not known now, keeps what was known |
| `run.answered` (40), taken, discard | any | `by_hand` 1 |
| `io.blob_close` of the agent's output list | any | `said.status` 1 (being read), when it was 0 |
| `run.said.ready` | any | `said`; sizes and counts stop at 65,535; no phase changes |
| `run.discard.wanted` | 4, 6, 7 | phase 8 |
| `run.discarded` | 8 | reason 0: phase 9; else stage 6, `reason`, `by_hand` 0, and the phase of what the row still holds: 6 with a pull request, else 4 with a patch, else 7 |

The pull request outlives the run: `run.pull` keeps asking after a discard, so its answers change the row in every phase as
long as they name the row's own pull request. They never change the phase.

A 65th row removes the oldest row in phase 4, 6, 7 or 9 whose `parent` is no longer in the book; if there is none, the
oldest row in one of those phases, and else the oldest row. A follow-up so stays while the run it went on from is listed
(one that is being discarded, and whose discard may fail): without its row that run could be published again. The remaining rows
move up and `evicted` counts the removal.

## Readers

All readers accept NULL and an empty book.

| Function | Answer |
|---|---|
| `run_ledger_find(book, run_id)` | the row with that run id, or NULL |
| `run_ledger_newest(book)` | the last row, or NULL when the book is empty |
| `run_ledger_live(book)` | the first row in phase 1, 2 or 3, else NULL |
| `run_ledger_can(row, verb)` | whether a verb (2 stop, 3 publish, 4 discard, 5 retry; any other false) is allowed |
| `run_ledger_title(row, list_text)` | the title a publish of the run takes: the one the brief read at Start, else the listed one |
| `run_ledger_freed(row)` | whether the factory, and no person, discards or discarded the run after its merge: phase 8 or 9, `pull_state` 2, `by_hand` 0 |
| `run_ledger_has_patch(row)` | whether a stored patch is named: size and hash are not 0 |
| `run_ledger_may_follow(row)` | whether another run may go on from its patch: a stored, good patch that no publish refused for good, also of a run that was cut off |
| `run_ledger_goes_on(book, row)` | whether a person is offered that: `run_ledger_may_follow`, fewer than `RUN_TRIES_MAX` tries, and no run at work on it |
| `run_ledger_follower(book, run_id)` | the newest row with this run as `parent`, else NULL (`run_id` 0 gives NULL) |
| `run_ledger_pressed_after(book, run_id)` | the number of the newest row with this run as `parent` that a press in a window started, else 0 |
| `run_ledger_continued_by(book, run_id)` | the newest working row with this run as `parent`, else NULL (`run_id` 0 gives NULL) |
| `run_ledger_working_after(book, run_id)`, `run_ledger_publishing_after`, `run_ledger_published_after` | the newest row that went on from this run at any remove (`run_ledger_went_on_from`) and is at work, publishing, or published, else NULL |
| `run_ledger_may_publish(book, row)` | whether Publish may be offered: the row allows it and none of the three names a run |
| `run_ledger_beside(book)` | the run in the row above the card: the second one at work, or the one that was at work when the newest was asked for (`beside`, folded from the starts; an older log has the same starts, so nothing new is stored) |
| `run_ledger_has_said(row)`, `run_ledger_has_words(row)` | whether the agent's words are stored; the second also with only a report, but not for a run made before `run.said`: its report passed an older key scan |
| `run_ledger_conflicts(row)` | whether its pull request is open and conflicts with main |
| `run_ledger_claims(row)` | where the checks the agent claims are: 2 in its pull request, also after a discard; 1 a publish is possible or runs and would put them there; 0 in none |
| `run_ledger_ending(row)` | how a run in phase 4 ended whose patch cannot be used (`verdict` not 0): 1 lost in a restart, 2 stopped, 3 crashed, 4 out of time, 5 the model's limit is reached, 6 the agent failed, 7 no changes, 8 the patch is refused; else 0. The phase stays 4; a reader shows this instead of "ready" |
| `run_ledger_unfinished(row)` | the same kinds 1 to 6 for a run in phase 4 with a good patch whose agent did not end well: the patch can be published, but the work may be half done; else 0 |
| `run_ledger_seconds(row, now_us)` | `(ended_us or now_us) - asked_us` in whole seconds, 0 for a zero time or negative difference, at most `UINT32_MAX` |

`run_ledger_can`:

| verb | true when |
|---|---|
| stop (2) | phase 1 with `base[0] != 0`, or phase 2 |
| publish (3) | phase 4 and `verdict` 0, and `refused` 0: no publish was refused for good (reason 13, the patch or the text of the pull request contains a key or a login token; trying again would send the same). `refused` keeps that reason whatever happens to the run later, so a discard that failed offers no Publish either |
| discard (4) | phase 4, 6 or 7 |
| retry (5) | phase 4, 6, 7 or 9 |

## Files

| File | Content |
|---|---|
| `run_ledger.h` | the state, which is the book, and the descriptor |
| `../run_book` | the row and book types, the phases, the row lookup and the readers, with their test |
| `src/run_ledger_glue.h` | the fold entry points |
| `src/run_ledger_glue.c` | the glue of `runtime.md` 5.2: thunks, fold table, selector and module object |
| `src/run_ledger_fold.c` | the folds, row append and eviction |
| `tests/ledger_bench.*` | the kit bench over the subsystem `run`, this module alone |
| `tests/run_ledger_test.c` | sizes, a whole life, failures, phases, eviction, saturation and refold |
| `tests/run_ledger_fuzz.c` | arbitrary sequences of ledger events against the book invariants |
