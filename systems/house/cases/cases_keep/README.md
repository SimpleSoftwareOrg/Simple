# cases.keep

The fold module of the case files (house system 6, `cases` slot 2; feature plan R-10, F536). It has no handler; it folds
two selectors that `cases.ask` reads. Everything it keeps is kept indefinitely: only an `erased` record of an owner
removes a case's texts and grants, and that record stays in the log.

| Selector | Bytes | Folds |
|---|---|---|
| `cases.book` | 73,752 | `cases.case_set`, `cases.access_set`, `cases.erased`, `rt.started`, `people.email_set`, `people.removed` |
| `cases.text` | 278,544 | `cases.case_set`, `cases.erased` |

`cases_keep_state` is both, 352,296 bytes.

## `cases.book`

`seed` (mixed with each `case_set`'s sequence number and with `rt.started`), `count`, `grant_count`, `unapplied` (records
refused by the fold) and two arrays:

- `cases[1024]` of 64 bytes: `opened_us`, `changed_us`, `case_id`, `number`, `opener`, `editor`, `assignee`, `night`,
  `event[16]`, `status`, `place`, `reason`, `erased`.
- `grants[512]` of 16 bytes: `case_id`, `person`, `end_day`, `level`. A case holds at most 16 grants (`house_access`'s
  limit), the book 512.

A `case_set` opens a case (its first record sets `opener` and `opened_us`) or changes one. It is unapplied when a value
is out of the catalog's bounds, the texts do not add up to the tail, the case is erased, its number would change, or the
book is full. An `access_set` of level 1 or 2 adds or changes a grant; level 0 removes it (unapplied when there is none).
A grant needs a live case. An `erased` of a case marks it erased and drops its grants; a profile erase (`target_kind` 2)
is F537's. `people.email_set` and `people.removed` drop every grant of that person (review point 1: a new address may be a
new person, so access is granted again on purpose). The drop does not compare times: one of these facts that is delivered
after a newer grant also drops it. That can only take access away, never give it, and the owner grants again; the history
of both kinds reached House before its first case, so no such delivery is expected.

## `cases.text`

A dense pool of 262,144 bytes and 1,024 entries of 16 bytes (`case_id`, `start`, `title_bytes`, `description_bytes`,
`erased`). A new text of a case replaces the old one: the old bytes are cut and the rest moved down, so the pool never
holds a stale copy. A text that does not fit (in the free bytes and the case's own old text) is dropped (`dropped` counts
them): a new case then shows no text and takes no entry, a changed case keeps its old text. Nothing is ever evicted; `cases.ask`
asks `cases_keep_room` first and refuses such an open. An erase cuts the case's text.

## Interface

`cases_keep_accepts`, `cases_keep_count`, `cases_keep_grant_count` (both read a stored count past the cap as the cap),
`cases_keep_find`, `cases_keep_grant_of`, `cases_keep_case_grants`, `cases_keep_text_of`, `cases_keep_room`,
`cases_keep_new_id` (a random unused nonzero id, 16 tries), `cases_keep_next_number(book, year)` (0 once 999 is used),
`cases_keep_mix`, `cases_keep_facts` (a case's facts for `house_access`; `cases.ask` and `cases.gate` decide on the same ones).

## Tests

`cases_keep_test` (sizes, opening, changing and cutting texts, out-of-range records, the 160 and 16,000 limits, the
1,024 cap, the full pool, erase, numbering, ids), `cases_keep_grants_test` (levels and end days, revoke, 16 a case, 512
a book, bad grants, erase and people changes drop grants, stored counts past the caps), `cases_keep_fuzz` (random
records with extreme sizes, ids and counts: grants always name live cases, at most 16 a case, the pool stays dense).
`tests/cases_keep_kit.c` drives the folds for these tests and for `cases.ask`'s.
