# run.order

A module of the `run` subsystem of the `factory` system (#302). It is the only one that decides whether something may be
done with a run. A press on the screen and a tool call both become the same `run.asked`; they differ only in `source` and
`call_seq`. It holds no state: it reads `run.ledger` and `run.issues`.

Each `run.asked` gets exactly one `run.answered` with the same `call_seq`, `verb` and `source`. When the answer is
*taken*, one event of work follows it, so the ledger has the row before the work reports.

| Verb | Refused with | Taken |
|---|---|---|
| start | bad issue (0 or over 99,999,999); refused (more than one hour); busy, with the working run's id | `run.brief.wanted`; the run's id is the seq of the `run.asked` |
| retry | unknown run; wrong state; busy | as start, with the old row's issue; the answer has the new id |
| stop | unknown run; wrong state | `run.container.stop` |
| publish | unknown run; wrong state | `run.publish.wanted` from the row, with the title the brief read at Start, else the listed one, or none |
| discard | unknown run; wrong state | `run.discard.wanted` |
| issues | never | `run.issues.wanted` |

`run_id` 0 means the newest row for a tool, and the answer names the real one. A press must name its run: with `run_id` 0 it is
refused as an unknown run, because the newest run may have changed since the screen was drawn. Which phase allows what is `run_ledger_can`. A wall
limit of 0 becomes one hour. A stop while the brief is being written is *wrong state*: it takes seconds, ask again.
