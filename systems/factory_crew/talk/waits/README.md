# talk.waits

Who waits for what, and who is woken (#1353). A pure event module of `crew.talk` (scope 2): no I/O, no memory of its own,
no sockets, no length rule of its own (it asks `lib/ds/waitrule`), and it starts no run. It is not linked into a program yet.

| Part | Content |
|---|---|
| handles | `talk.wait_asked`, `talk.said`, `talk.given`, `talk.answered`, `clock.tick`, `rt.started` |
| folds | the above plus `talk.wait_over` and `clock.wake` |
| emits | `talk.wait_over`, `clock.wake` |
| book | 64 runs with 4 waits, 16 done keys and 4 streaks each; 64 recent events; 64 resumes; 64 refused keys; 47,656 bytes |
| scratch | the same size as the book |

## Differences from the issue text

- `crew_talk_records.h` defines four `what` values: `CREW_WAIT_FOR_MESSAGE` (1), `CREW_WAIT_FOR_ANSWER` (2),
  `CREW_WAIT_FOR_LANDING` (3) and `CREW_WAIT_FOR_LIMIT` (4). There is no "build result" value in the catalog.
- `crew_talk_catalog` has no landing, limit-reset, halt, gone or `work.seat_asked` event, and `systems/factory_crew` has no
  `foreign` catalog or routes to `work` yet. This module does not change any catalog or `.lock`.
  - Nothing can wake a wait for a landing or a limit yet. So `waitrule` is asked with `can_go_on = false`: such a wait always ends with
    `CREW_WAIT_STILL`, never with `CREW_WAIT_REST`, however often it is asked.
  - Halted (`CREW_WAIT_HALTED`) is folded if present in a log, but nothing emits it. `CREW_WAIT_GONE` is emitted for a wait that was refused
    because a table is full; no event says yet that a run is gone.
  - When a resting wait matches `talk.said`, `talk.given` or `talk.answered`, no second `talk.wait_over` is emitted; a
    `waits_resume` entry holding `run` is kept for the future `work` wiring to read via `waits_resume_at`. Each resting wait gives its own entry, so
    a run that rested in two waits can stand there twice.
  - **Nothing empties this list yet.** It always holds the newest 64, oldest first. A reader goes on after the largest `result` it has read
    (`result` is the number of the event and only grows; entries of one event stand together).
- `waitrule_usual()` caps one hold at 540 seconds (9 minutes). So 64 open waits wake once at their earliest hold deadline
  (never polling each second), and 64 resting waits cause zero wakes over a full hour (3,600 seconds).

## Rule agents-R6

- `(run, key)` identifies one wait. `key` may be 0; `run` is 1 or more.
- Repeating `(run, key)` while the wait is open or after it ended (one of the 16 newest done keys of that run, or one of the 64 newest keys
  refused for want of a run) changes nothing, emits no `talk.wait_over`, and counts in `repeated_keys`.
- Each wait ends with `talk.wait_over` once, for the first reason that comes:
  - A matching `talk.said` (from another run, passing `crew_talk_said_holds`), a notice handed to this run, or `talk.answered`
    ends it with `CREW_WAIT_HAPPENED` and `result` set to the event's `head->seq`.
  - A `talk.said` refused by `crew_talk_said_holds` is ignored when handled and when folded.
  - So is a `talk.answered` that the catalog says a reader refuses, as far as its record alone tells it (`waits_answer_holds`): an answer
    without an author, a default with an author, with a text or without a choice (no question has the default 0), an answer of a person, a lead
    or an agent with `choice` 0 and no text, and a `text_seal` other than 0 when the author is no person.
  - **Not checked here:** the two rules that need the question, a `choice` that it does not have and a default other than its
    `default_choice`. This book keeps no questions, so such an answer ends a wait.
  - If the matching event already stands in the 64-entry `happened` ring when `talk.wait_asked` arrives, it ends at once, the oldest match first.
  - A wait that finds no place (the 5th of a run, or a 65th run) ends at once with `CREW_WAIT_GONE` and `result = 0`.
  - Otherwise `waitrule_ask` decides with `waitrule_usual()`, `expected_s = 0` and `can_go_on` only for a message or an answer:
    - `WAITRULE_HOLD`: keep open until `now_us + hold_s` (ceiling-rounded to whole seconds in `waits_need`, capped at 3,600 s).
    - `WAITRULE_STILL`: emit `CREW_WAIT_STILL` with `result = 0`, and remember `stills` and `started_us` for `(run, what, about)`
      so the next call with a new `key` continues the streak.
    - `WAITRULE_REST`: emit `CREW_WAIT_REST` with `result = 0`, clear the streak, and leave the slot in `WAITS_STATE_RESTING`
      with no timer until the event arrives later.
- What a run has seen is one bit for each place of the ring, not a highest number. So a newer event never hides an older one that was not reported.
  - An event is seen when it ended a wait of the run, woke the run from its rest, or when `talk.given` says that the run was handed it.
  - A wait asked later does not end on a seen event. All waits that were open when the event came end on it, also two of one run.
  - Exception: a wait for the answer to a named question (`about` not 0) ends at once each time, as long as the answer stands in the ring.
  - A `talk.given` whose `said` stands in the ring is no new event and ends nothing by itself. It also counts for a run that has not waited yet,
    unless all 64 runs of the book have active waits.
  - A `talk.given` whose `said` does not stand in the ring counts as a new message for that run, once: a notice, a message that 64 newer
    events pushed out, or one that was refused here.
- Wait timestamps: `now_us == INT64_MIN` (unknown time) leaves `has_time = 0` and requests a 60-second wake; the first
  `clock.tick` with known time anchors the hold from that tick. Additions clamp at `INT64_MAX`, and `waits_need` reports
  the remaining time even when `until_us` equals `INT64_MAX`.
- A restart (`rt.started`) keeps all open waits, resting waits, done keys, streaks, happened entries and resumes, and
  posts the `clock.wake` for the earliest open wait.
- `talk.wait_over` has `most = 64` (`EV_MAX_MOST`). When more than 64 waits expire or match at once, 64 are emitted and
  the module asks for another tick 1 second later to finish the rest.

## Limits

| Table | Limit | When exceeded |
|---|---|---|
| runs | 64 | evicts the oldest idle run (0 open and 0 resting waits); what it had seen and its done keys are forgotten; if all 64 have active waits, the wait ends with `CREW_WAIT_GONE` and counts in `dropped_runs` |
| waits per run | 4 (open + resting) | the 5th ends with `CREW_WAIT_GONE` and counts in `dropped_waits`; duplicates of an existing key are ignored first |
| done keys per run | 16 | oldest done key is replaced |
| streaks per run | 4 | oldest streak is replaced |
| recent events (`happened`) | 64 | oldest entry is replaced |
| refused keys of runs without a place (`refused`) | 64 | oldest is replaced; the same key asked again is then a new wait |
| newest resumes (`resumes`) | 64 | the oldest is replaced and counts in `dropped_resumes` |
| emits per step (`talk.wait_over`) | 64 | remaining due or matching waits finish on the next tick (1 s later) |

## What it does NOT do

- No sockets, network, or external I/O.
- No custom length rule: it only calls `waitrule_usual()` and `waitrule_ask()`.
- Does not emit `work.seat_asked` or start a run, and does not take a resume out of its list.
- Does not end a resting wait by time: it keeps its place until its event comes.
- Does not notice a landing or the reset of a limit, a halt or a run that is gone (no such event exists in `crew_talk_catalog`).

## Tests

| Test | Covers |
|---|---|
| `waits_order_test` | `it_happened_just_before`, `just_after`, `in_the_same_step`, boundary `until_us - 1` vs `until_us` us, `talk.said`, a notice given twice, `talk.given` keeping message order, invalid `talk.said` ignored, `talk.answered`, an event that ended a named wait is seen for `about = 0`, no self-wake on own `talk.said` |
| `waits_answer_test` | each refused form of `talk.answered` when handled and when folded, a good answer after a refused one gives its own number to an open and to a later wait, the forms that hold, a refused answer sends no waits that are still due |
| `waits_seen_test` | a message given after the end or before the first wait is not new, a given answer, one later wait for each message, all open waits end together, a message named by its own number, a named answer stays there, an older answer or message is not lost, a place of the ring used anew, `talk.given` with a full book |
| `waits_key_test` | `the_same_key_twice_is_one_wait` (open, ended by happened/still/rest, `key = 0`, different runs), run/wait/done/refused limits at limit and limit + 1, a refused wait ends once with `CREW_WAIT_GONE`, idle-run eviction |
| `waits_idle_test` | `sixty_four_waiting_runs_cause_no_steps` (64 open waits need one wake at 540 s, 0 emits before 540 s; 64 resting waits need 0 wakes over 3,600 s), > 64 expiring and > 64 matching waits across ticks |
| `waits_restart_test` | `after_a_restart_every_wait_is_still_there` (open wait + wake, resting wait -> resume after restart, done key dedup, streak preserved, refold equals state) |
| `waits_rule_test` | `waitrule` hold/still/rest lifecycle, streak across new keys, streak reuse and oldest eviction after 4, `warm_s > 300` never resting by count, unknown time `INT64_MIN` anchored on tick, untimed + timed open waits keeping 60 s wake, `INT64_MAX` clamped hold remaining time and tie ordering, landing and limit waits never rest, a resting wait for a message, `CREW_WAIT_HALTED`/`CREW_WAIT_GONE` folds, the newest 64 resumes stay |
| `waits_fuzz` | random steps (up to 48 over 8 runs) via `talk.wait_asked`, valid `talk.said`, `talk.given`, `talk.answered` (whole and refused), `clock.tick` (including unknown time), and `rt.started`, duplicate keys, `key = 0`, invariants (no double `wait.over`, each asked wait is open or ended, no rest for a landing or a limit, active/resume bounds), and full refold; does not fuzz more than 64 runs, `CREW_WAIT_HALTED`, or standalone `clock.wake` folds or invalid `talk.said` |
