# run.order

A module of the `run` subsystem of the `factory` system (#302). It is the only one that decides whether something may be
done with a run. A press on the screen and a tool call both become the same `run.asked`, or `run.start.asked` for a start; they differ
only in `source` and `call_seq`. It holds no state: it reads `run.ledger` and `run.issues`.

Each of them gets exactly one `run.answered` with the same `call_seq`, `verb` and `source`. When the answer is
*taken*, one event of work follows it (for a start its limits first), so the ledger has the row before the work reports.

| Verb | Refused with | Taken |
|---|---|---|
| start | bad issue (0 or over 99,999,999); limit out of range (1 ms to one hour, 1 to 500 steps); busy, with the working run's id | `run.limits.set` and `run.brief.wanted`; the run's id is the seq of the question |
| retry | unknown run; wrong state; busy | as start, with the old row's issue; the answer has the new id |
| stop | unknown run; wrong state | `run.container.stop` |
| publish | unknown run; wrong state | `run.publish.wanted` from the row, with the title the brief read at Start, else the listed one, or none |
| discard | unknown run; wrong state | `run.discard.wanted` |
| issues | never | `run.issues.wanted` |

`run_id` 0 means the newest row for a tool, and the answer names the real one. A press must name its run: with `run_id` 0 it is
refused as an unknown run, because the newest run may have changed since the screen was drawn. Which phase allows what is `run_ledger_can`. A start
in the old `run.asked` and one in `run.start.asked` become the same question (`run_order_of_asked`, `run_order_of_start`), and one
function gives both the defaults: one hour, 150 steps. In `run.asked` a wall limit of 0 means that none was given. A stop while the brief is being written is *wrong state*: it takes seconds, ask again.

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
