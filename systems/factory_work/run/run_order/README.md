# run.order

A module of the `run` subsystem of the `factory` system (#302). It is the only one that decides whether something may be
done with a run. A press on the screen and a tool call both become the same `run.asked`, or `run.start.asked` for a start; they differ
only in `source` and `call_seq`. It holds no state: it reads `run.ledger`, `run.issues`, `factory.projects` (may
a run start in this project) and, for a press on the screen, `run.screen`.

Each of them gets exactly one `run.answered` with the same `call_seq`, `verb` and `source`. When the answer is
*taken*, one event of work follows it (for a start its limits first), so the ledger has the row before the work reports.

| Verb | Refused with | Taken |
|---|---|---|
| start | bad issue (0 or over 99,999,999); limit out of range (1 ms to one hour, 1 to 500 steps); busy, with the id of the run in the way | `run.limits.set` and `run.brief.wanted`; the run's id is the seq of the question |
| retry | unknown run; wrong state; busy | as start, with the old row's issue and its two limits (the defaults for a row that has none); the answer has the new id |
| again (`run.again.asked`) | unknown run (also `run_id` 0 for a tool); wrong state (not `run_ledger_may_follow`: ready with a good patch, or published with a pull request that is open as far as `run.pull` has seen; empty patch, or patch hash differs); tries at `RUN_TRIES_MAX`; busy; a note that shows nothing (*a value was not allowed*); patch blob gone or wrong size | `run.answered` (verb retry), `run.follows`, `run.limits.set`, `run.brief.wanted`; the answer has the new id |
| stop | unknown run; wrong state | `run.container.stop` |
| publish | unknown run; wrong state, also when the agent was cut off (`run_ledger_cut_off`) or a run that went on from it, at any remove, is published (`run_ledger_published_after`); busy while such a run is at work or publishing (`run_ledger_working_after`, `run_ledger_publishing_after`), with the id of that run; from the screen also *unread*: the patch page of that run is not open with every part counted (`run_screen_opened`), or showed a part less than one second before | `run.publish.wanted` from the row, with the title the brief read at Start, else the listed one, or none |
| discard | unknown run; wrong state; from the screen also *unread*: the run can still be published and its patch page is not open (`run_screen_shows`; no part has to be counted) or showed a part less than one second before | `run.discard.wanted` |
| issues | never | `run.issues.wanted` |

Retry, another try with a note, Discard of a run with nothing to publish and Start in the issue list are also *unread* from the screen within one second after the page moved (`run.order`, see "A page that just moved" in `../run_screen/README.md`); Stop and the tools never are.

The second guards against a double click: the button that opens the page can lie where Publish or "Discard for good" comes. Both times are
those of the events, the press and the part shown, so a replay answers the same. One rule (`is_still`) holds both: a time that lies in the
future, because the clock was set back, counts as over. Else a press would be refused until the clock has
caught up. Without a time (0 or below: the clock could not be read) there is no second to judge, so Publish and "Discard for good" are refused.

`run_id` 0 means the newest row for a tool, and the answer names the real one. A press must name its run: with `run_id` 0 it is
refused as an unknown run, because the newest run may have changed since the screen was drawn. While more than one run is working a
tool call with `run_id` 0 is refused too (the tools say "name the run"). Which phase allows what is `run_ledger_can`.
A run is working while it prepares, runs or harvests; one whose container could not be removed stays harvesting. A start or
retry is busy when a working run has the same project and issue, or when `run_ledger_limit` runs are working (1 to 4,
`FACTORY_RUNS_AT_ONCE`); then the newest working run is named. A lowered limit stops nothing. A start in the old
`run.asked` and one in `run.start.asked` become the same question (`run_order_of_asked`, `run_order_of_start`), and one
function gives both the defaults: one hour, 150 steps. In `run.asked` a wall limit of 0 means that none was given. A stop
while the brief is being written is *wrong state*: it takes seconds, ask again.

## The project

`run.project.asked` starts a run of the project it names; every other way to start means project 1. A run stands in the way
of another one when project **and** issue are the same, so issue 12 of two projects can run at once. The number that may
run at once counts all projects together. A retry and a follow-up stay in the project of their run.

`run.project.set` follows `run.answered` in the same step; a run of project 1 that was asked in the old way has none.
A role other than building and a program that is named are answered with "refused" (6).
A project that is held or closed in the book of projects (`factory.projects`), or that the book does not name (project 1 excepted), starts nothing: start, retry and a follow-up are answered with
"refused" (6) and the id of the old run, or 0. Stop, publish and discard stay possible, and other projects go on. While the book is
still empty, as in a log of before the projects, nothing is held back.

## The place

A run that is taken gets the lowest place, 1 to 4, that no working run holds; so a place is free again only when the
run that had it has collected its patch, which is after its container is removed. For places 2 to 4 `run.place.set` follows
`run.limits.set` in the same step; place 1 has no event. `run.ledger` keeps it in the row (0 reads as 1).

## The step limit

`run.agent.read` is handled: it carries the count of the steps the agent has begun, once per chunk of its output. When a
running row has a step limit, nobody has stopped the run yet and the count is over the limit, `run.limits.reached` and
`run.container.stop` follow. From there it is the stop of a person: the container ends and the patch is collected and scanned.
A chunk that begins many steps makes one stop, and the last step allowed is never cut. The step over the limit has already
begun when it is seen. When the container was already ending at its wall limit, the time stays the reason that is shown.

## A merged pull request frees its run

`run.pull.seen` is handled too: when it says merged, and the row of its `run_id` holds the same pull request, did not know
of a merge before (a handler sees the ledger as it was before the event) and may be discarded, one `run.discard.wanted` for
that run follows. No `run.answered` is sent, because nobody asked; the ledger tells the two apart by that. An open or closed
pull request, another number, or a run that a person has discarded already sends nothing. A failed discard is not tried
again by itself; a person can ask for it.

These cases stay with a person:

- a pull request whose merge was seen before this build ran;
- one merged more than a day after it was published, because `run.pull` has stopped asking by then;
- more than eight open pull requests: `run.pull` keeps eight, and gives up the first of them for a ninth;
- one that was closed, then reopened and merged, because a closed one is not asked about again;
- a freeing that failed: a restart came in the middle of it, or `run.keep` had no free place, because four programs were running at the
  moment the merge was seen (the question about the pull request is one of them);
- a run that is no longer among the 64 rows of the ledger: nobody can discard it from the factory, its files have to be removed by hand.

A start only folds the log and frees nothing. But `run.pull` asks about every open pull request about a second later, so one that was
merged while the factory was off is freed then.
