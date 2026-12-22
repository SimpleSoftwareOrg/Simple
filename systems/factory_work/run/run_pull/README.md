# run.pull

A module of the `run` subsystem of the `factory` system (#308). While a published pull request is open it asks
GitHub now and then how the pull request's checks stand and whether it conflicts with main. It emits
`run.pull.seen` only when the parsed counts change and `run.pull.merge` only when the merge word changes. It is pure: no I/O, no allocation, no writable data.

| Part | Contract |
|---|---|
| module name | `run.pull`; descriptor `run_pull_module` |
| state | `run_pull_state`: one `run_pull_table`, 400 bytes |
| selector | `run.pull`, 400 bytes, wake `wake_s` |
| scratch | one `run_pull_table`, 400 bytes |
| claim | fold of `run.published` |
| reads | `run.pull` only |

The table has eight slots of 48 bytes (`RUN_PULL_SLOT_BYTES`), `wake_s`, `evicted` and `claims`. A slot holds the
published `run_id`, the `step_run` of its current child step, `pull`, `left_s`, `life_s`, counters `used`, `asking`,
`misses`, `has`, the last parsed `pull_state seen`, the marks `fresh_left` and `fresh_life`, and `unsure`.
`pull.h` is the pure parser of the `gh` line.

## Claim

The fold of `run.published {run_id, issue, pull, head}` claims the slot with that `run_id` if it is already in the
table (the slot starts over), else the first free slot, else the first merged, closed or expired slot, else slot 0
and `evicted` grows by one. `claims` grows by one for every claim. A fresh slot has `left_s` 30, `life_s` 86,400,
no misses, no `seen`, `asking` 0 and `step_run` 0.

## Time and questions

`missed` reaches back to the clock's previous tick, which may lie long before a claim or an answer: the clock is
silent while nobody asks. So every record that sets `left_s` or `life_s` outside a tick (the claim, an ending, a
restart) also sets its mark, and the next tick clears the mark and takes nothing off that count (ruling BJ5). The
marks are separate: after an answer the wait starts anew while the life goes on. While a waiting slot has
`fresh_left` the need is 1. A wait can end late, by the time to that first tick, never early. Every other tick takes
`missed + 1` seconds from a used slot's `left_s` and `life_s`, not below 0. A slot is **waiting**
while used, `life_s > 0` and not merged or closed; it is *resting* otherwise. The need is the least `left_s` of the
waiting slots, 1 when that least is 0, and none while a slot is asking. A tick whose folded copy has a waiting slot
with `left_s` 0 and no slot asking sends one `run.wanted` for the first such slot: program `gh-pull`, cwd `gh`, one
argument (the pull number, NUL ended), wall limit 120,000 ms, `stream_mask` 3. The child id is
`steps_id(tick_seq, STEPS_PULL)` (field 40): the base is the seq of the clock tick that sends the question, not the
slot's `run_id`, so a repeated question never reuses a run id `run.keep` still holds. The fold of that `run.wanted`
sets `asking` 1 and stores `steps_run(id)` in the slot's `step_run`; an answer belongs to the slot whose `asking` is
1 and whose `step_run` equals the step's base.

## Answers and endings

`proc.output_stored` of stdout chunk 0 for the asking step opens its blob (the event carries the hash), parses it
with `pull_read`, and when it is valid and differs from `seen` or `has` is 0 emits `run.pull.seen
{run_id, pull, total, passed, failed, pending, state}`. Its fold stores `seen` and sets `has` 1. In the same step it
emits `run.pull.merge {run_id, pull, merge}` when the pull request is open, the line has a merge word and it differs
from `seen.merge`; that fold stores it. A merged or closed pull request tells no merge: GitHub answers `UNKNOWN` then. A refused line is
not a miss and changes nothing; a repeated answer emits nothing.

All seven endings (`proc.exited`, `proc.killed`, `proc.timed_out`, `proc.unknown`, `proc.start_refused`,
`run.refused`, `run.lost`) of the asking step clear `asking`. `proc.exited` with exit 0 and one stdout chunk sets
`misses` 0 and `left_s` 60 when `seen.pending > 0`, `seen.total == 0` or `seen.merge` is unknown, else 300. GitHub works the merge out
in the background after a question, so the first answer after a change of main can be `UNKNOWN`; the next question then comes
after a minute, for at most five such answers in a row (`unsure` counts them); from the sixth on it is 300 again. A known
answer sets `unsure` to 0. Any other ending raises `misses`
(up to 9) and sets `left_s` 60, 120, 240, then 300. Any other id is ignored. Ending handlers only post the clock
wake with `clockwake_after_step`; the tick handler posts with `clockwake_after_tick`; `run.published` posts with
`clockwake_after_step`.

## Restart

The fold of `rt.started` sets `wake_s` 0, clears `asking` and sets `left_s` 1, fresh, on every waiting slot; its handler
posts the wake with `clockwake_after_start`. `run_pull_clock_probe` names `run.pull` and `wake_s`.

## Handlers and folds

Handlers: `run.published`, `clock.tick`, `proc.output_stored`, the seven endings and `rt.started`. Folds:
`run.published`, `run.wanted`, `run.pull.seen`, `run.pull.merge`, the seven endings, `clock.tick`, `clock.wake` and `rt.started`.
Emits: `run.wanted` and `clock.wake` on a due tick, `run.pull.seen` and `run.pull.merge` on a changed answer, `clock.wake` from claims,
endings and restarts.

## Tests

`tests/pull_bench.*` is the bench over `run.keep` and `run.pull`, with the kit's `need` hook on. `tests/run_pull_test.c` covers the first question
after 30 s, 60 s while pending, 300 s when settled, no question after merged or 24 h, repeated answers, pending /
failed / merged answers, the miss waits and clearing them, two due pull requests one child at a time, an ignored
field 24 step id and refolding. `tests/run_pull_end_test.c` covers each of the seven endings, restart within 1 s,
eviction by the rule and the same step twice on a bench with `run.keep`. `tests/run_pull_time_test.c` covers idle
time before a claim, an answer and a miss, a stall in the wait and the end of the day. `tests/run_pull_merge_test.c`
covers a conflict beside green checks, its end, the unknown answer, its wait and the bound on it, and a merged pull request. `tests/run_pull_odd_test.c`
covers malformed and huge output, a rate limit, a pull request closed by hand, checks that never appear, four live
runs (`run.keep` refuses: a miss) and the answer for an evicted slot.
