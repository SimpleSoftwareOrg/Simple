# cases.audit

The folding module behind the case audit (house system 6, `cases` slot 2; feature plan R-10, F538). It has no handler and
emits nothing. It folds `cases.viewed`, the record every `cases` call writes in the same step as its answer, and
`cases.media_seen` (F540), the same record of a request for an uploaded file, with the file's number and the reason of a refusal, and counts
`rt.step_refused` of House (a refused step answered no one, so it has no `cases.viewed`).

Selector `cases.audit`, 499,752 bytes, two windows of 48-byte rows:

| Window | Rows | Holds |
|---|---|---|
| allowed | 8,192 | one row a call that was allowed: every read and every change |
| refused | 2,048 | calls that were refused, not found or invalid |

The windows are only what `get_case_audit` can show. The event log keeps every `cases.viewed` record for good, so a row
that leaves a window is not lost. This is the one `cases` table that overwrites its oldest rows.

An allowed view of a know-how article's file (F535) stays out of the window and is only in the event log: a training photo that everybody opens would
push out the views of cases. A refused one, and every file added, is shown.

What left a window is counted: `cases_audit_older_calls` for each window (a shared refused row counts all its calls), and
`cases_audit_older_of` for the allowed calls of one case (1,024 cases). `get_case_audit` prints the time of the oldest row
it still holds and these counts, so a busy case that pushes out another one's rows shows in the other one's count.
The full trail of one case, of any age, comes from the event log offline: `tools/lake/cases/README.md`.

## Flood protection

Refused calls never push out an allowed one, because each has its own window. Of one person's refused calls on one local
day the first 64 get a row each; the rest share one row with the count and the first and last time. That shared row names
no case, so it matches every case and profile filter.

## Its text side

`cases_audit_show.h` reads the filters of `get_case_audit` and writes its rows, 50 a page, with how far back they reach.
A file request reads `media get`, `media attach` or `export`, the case, `file <number>` and, when refused, why. The browser got the
same 404 for all of those reasons; only this view tells them apart.
`cases.ask` checks the rights and the filters' case and profile first. `cases_ask_audit_test` tests it end to end.

## Tests

`cases_audit_test` pins a kept row, the 64 rows and the shared one, a new day, both full windows, the counts of what left them, the filters and the
refused steps. `cases_audit_fuzz` folds random calls and checks that the two windows stay apart and sound.
