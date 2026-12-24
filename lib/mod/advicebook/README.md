# lib/mod/advicebook: `advicebook.keep`

A program proposes, a person decides: for example to remove a button that 990 of 1,000 opens did not need. This book asks once and keeps the
answer. The events, the state and all readings are in [catalog](catalog/README.md); here is the module.

| Part | Content |
|---|---|
| module name | `advicebook.keep`; descriptor `advicebook_module` |
| handles | `advicebook.found`: sends one `advicebook.made` when this advice may be asked now, else nothing |
| folds | all four events into `advicebook.book` |
| selector | `advicebook.book`, the whole state, 311,304 bytes |
| scratch | none |

## What it is for, and nothing else

Asked once; "rare but needed" for ever; "not now" for 90 days. Priorities, limits and the work itself belong to the requests. It draws no screen,
makes no request and sends no notice.

**Only a person's answer changes anything.** The module sends no other event than `made`, and `made` only puts a question on the list. "Make a
request" is the yes and carries the person, so nobody has to be asked a second time.

## Use

1. The program for proposals hands in each one as `advicebook.found`, as often as it likes: the same one is harmless.
2. A page shows `advicebook_list(book, ADVICEBOOK_OPEN, ...)`. Whoever sends an `answered` asks `advicebook_may_answer` first and shows the
   reason when it is refused. He also asks whether the person may do it: this module knows no rights.
3. Whoever makes the request handles `advicebook.answered` and calls `advicebook_request` with the event and the time of its head. It gives the
   entry for a yes that counts, once, and `NULL` for everything else. Handlers see the book from before the event, so this works there and only there.
4. The program sends `advicebook.gone` when the element is gone or is used now.
5. `advicebook_list(book, ADVICEBOOK_RARE_BUT_NEEDED, ...)` is the list of what a person wants to keep, for the program that proposes.

Hand in one proposal in a step. When one handler sends the same one twice, both get a `made`, but only the first is in the book and can be
answered.

## Tests

| File | Proves |
|---|---|
| `tests/advicebook_ask_test.c` | asked once, 90 days, never again, what makes two proposals the same, two projects |
| `tests/advicebook_answer_test.c` | no request without an answer, each reason for a refusal, what `gone` does |
| `tests/advicebook_figures_test.c` | people of one day and whether they were counted, days, "only rare", cases, the project, lengths of the texts |
| `tests/advicebook_room_test.c` | 64 open, 512 known, who gives his place |
| `tests/advicebook_replay_test.c` | a restart after each event of a story, and the same story twice |
| `tests/advicebook_fuzz.c` | the book against a second plain computation, also when it is full, and any bytes as events |
