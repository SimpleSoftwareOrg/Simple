# work.marks

How good each model is in each job from checks, readers, landings, releases, people and exams, plus the price to expect
of one run and rule agents-R10 (#1255). A pure module over `lib/ds/scorebook`: no I/O, no memory of its own, no choice of
an account. It proposes nothing by itself; `better` or `worse` answers a question, and changing the table stays with a
person or the lead. It is not linked into a program yet.

| Part | Content |
|---|---|
| handles | `crew.asked` 17 (role) and 19 (exam), `crew.work_judged`, `crew.seat_cost` |
| folds | `crew.asked` 19, `crew.seat_given`, `crew.seat_ended`, `crew.seat_cost`, `crew.work_judged`, `crew.exam_done`, `crew.role_set` |
| emits | `crew.exam_done`, `crew.role_set`, `crew.answered` |
| kept | 528,504 bytes: 64 scorebook cells and what each keeps of its gone pieces, 64 model names, 64 exams, 64 roles, 4,096 runs, 8 factory owners |

## Judgements and costs

- `crew.seat_given` registers the run (`head->seq`), its item, job, work class and model name, and opens or increments
  the piece in `scorebook` with `SCOREBOOK_TRIED` once per run.
- `crew.seat_cost` replaces that run's previous `list_price` and `share_ppm` in its `scorebook` piece without adding a
  second try. Exact wider totals (128-bit price, 64-bit share) are kept per piece so replacing a cost below
  `UINT64_MAX` / `UINT32_MAX` after saturation restores the exact total. A cleared `CREW_COST_KNOWN_PRICE` bit sets
  the run's price contribution to 0 (unknown in `scorebook`).
- **A gone piece.** A cell keeps 64 pieces. When a piece leaves, its runs are detached: a later word about them (an end,
  a judgement of the author or of the reader, a missed fault) changes nothing and is counted in `gone_pieces`, a later
  `seat.cost` changes only the run record. Neither touches a piece of the same item that was opened again.
- **How long a run is known.** A new run takes an empty place, then the place of the oldest detached run, and only when
  all 4,096 runs belong to pieces that still stand, the place of the oldest run. So many seats of a busy model do not
  push out the run of a slow one. A judgement about a run that is no longer known is counted in `unknown_runs`, and its
  piece stays as it was: a piece taken back that late still counts as accepted.
- `crew.seat_ended` with `item_end == CREW_ITEM_UP` (the item goes to the next rung) records `SCOREBOOK_GIVEN_UP`. No
  other end does, whatever the verdict: a request that was dropped or refused from outside, a limit or one fault of the
  work leaves the piece open, and the same model may still land it.
- `crew.work_judged` records `SCOREBOOK_CHECK_GREEN` / `SCOREBOOK_CHECK_RED` (checks; first check only counts),
  `SCOREBOOK_SENT_BACK` (reader, landing, release, person), `SCOREBOOK_LANDED` (landing, release, person),
  `SCOREBOOK_TAKEN_BACK` (landing, release, person), and `SCOREBOOK_READ` (reader findings and missed faults).
  `CREW_PASSED` never marks a piece accepted or landed.
- A later `CREW_UNDONE` updates the same piece: landed today and taken back within 14 days (including at exactly
  14 days) is not accepted. `CREW_UNDONE` before `CREW_LANDED` is refused and counted in `bad_judgements`.
- A reader finding counts as right only in `event->right` (findings that led to a code change or a red test).
  `right > findings`, `findings > SCOREBOOK_FINDINGS_MOST`, invalid `judge`/`result`, mismatched `item`, or
  `CREW_LANDED`/`CREW_UNDONE` from a reader are refused and counted in `bad_judgements`. `CREW_JUDGE_CHECKS` accepts
  only `CREW_PASSED` and `CREW_SENT_BACK`.
- Findings without a `judging_run` are credited to nobody.
- A reader judgement with `result == CREW_PASSED` and `findings == 0` does not open a read entry with zero findings.
- `CREW_MISSED` adds `findings` (or 1 when `findings == 0`) to `missed` on `judging_run` while keeping earlier
  `findings` and `right`, clamped to `SCOREBOOK_FINDINGS_MOST`. It is accepted from `CREW_JUDGE_READER`,
  `CREW_JUDGE_LANDING`, `CREW_JUDGE_RELEASE`, and `CREW_JUDGE_PERSON`, and refused from `CREW_JUDGE_CHECKS`.
  A later `SCOREBOOK_READ` preserves earlier `missed`.
- Unknown runs are never guessed; they increment `unknown_runs`. Unknown timestamps (`INT64_MIN`) and negative
  timestamps pass 0 to `scorebook`: a piece that landed at such a time counts as past its 14 days.

## Rule agents-R10 and one plain run in ten

- `crew.asked` 17 (`CREW_ASK_ROLE`) packs `job`, `work_class`, `rung`, `program`, `effort`, `vendor` in bytes 0 to 5
  of `value` (bytes 6 and 7 must be 0), `second == 0`, `until_us == 0`, `text_seal == 0`, and model text (1 to 64 bytes
  matching `[A-Za-z0-9][A-Za-z0-9_./-]{0,63}`). `person` must be in `factory_owners`, else `CREW_NOT_YOURS`.
- With `about != 0`, the exam must exist (`CREW_NOT_FOUND` otherwise) and match `job`, `program`, `vendor`, `effort`
  and `model` (`CREW_BAD_VALUE` otherwise). The role is stored with `not_examined == 0`.
- With `about == 0`, only `CREW_CALLER_PERSON` may set the role; `CREW_CALLER_PROGRAM` is refused with
  `CREW_NOT_AGREED`. A role set by a person's word alone has `not_examined == 1` in `marks_role` and `marks_choice`.
- Folding `crew.role_set` directly with an unknown or mismatched non-zero `exam` is ignored and counted in `bad_roles`.
- **Closed** is a piece that was given up, that was taken back within 14 days, or whose 14 days since landing are over.
  Failures close at once and count too: proven means known well enough, not good. Pieces that left their cell go on
  counting: `marks_gone` keeps the number of failures and the 30 earliest landings, so a model with more work than 64
  pieces in 14 days is proven too. A piece that left before it ended is never counted.
- `marks_choose` returns the lowest available rung for `(job, work_class)` when `work_class != CREW_PLAIN` or when no
  model of that job and class is proven, that is, has at least 30 closed pieces. On `CREW_PLAIN` once at least one model is proven, non-trial turns return the lowest proven rung
  (`is_trial == false`), and while an unproven model also exists it gets 1 run in 10 (`turn % 10 == 9`) at the lowest
  unproven rung (`is_trial == true`). With no proven model (including an empty scorebook on day one), every job uses
  its lowest available rung for all runs (`is_trial == false`). `CREW_HARD` never runs trials.

## Exam rows (`crew.asked` 19)

- Only a factory owner (`CREW_NOT_YOURS`) with `CREW_CALLER_PERSON` (`CREW_NOT_AGREED`) may submit an exam row.
  `about`, `second`, `value`, `until_us` and `text_seal` must be 0 (`CREW_BAD_VALUE`).
- The text must be one exact `exam 1` row (up to 512 bytes, optional single trailing `\n`, single spaces, no `\r` or tabs; `tools/crew/exam` was removed on 31 December 2026, last in 63113b7d2):
  `exam 1 digest=.. job=.. vendor=.. program=.. model=.. effort=.. arm=.. right=.. asked=.. seconds=.. tokens=.. price=..`
- Every field is checked in order: 64 lowercase hex digits for `digest`, known names for `job` (9 jobs), `vendor` (3),
  `program` (3) and `effort` (6), `model` (1 to 64 bytes), `arm` (1 to 32 bytes `[a-z0-9][a-z0-9-]{0,31}`), canonical
  decimal integers (`0` or `[1-9][0-9]{0,14}`), `asked >= 1`, `right <= asked`, `seconds <= UINT32_MAX`, `tokens` and
  `price` either `-` or `<= 999999999999999` (15 digits; `MARKS_NUMBER_DIGITS_MOST`), `right` and `asked` at most 65,535.
- A broken row emits no `crew.exam_done`, answers `CREW_BAD_VALUE`, and records `{asked, offset, field, code}` in
  `last_exam_err` (`marks_parse_exam` returns the last three). `offset` is the first byte that is wrong, or the start of a
  value that is wrong as a whole. Because `crew.exam_done` has no `known` bits, `-` for
  `tokens` or `price` is encoded as 0 in the event.
- The same `(digest, job, program, model)` handed in twice emits no second `crew.exam_done` and answers `CREW_DONE`
  with `made` equal to the first exam's number (`head->cause` of `crew.exam_done`, or `head->seq` when folded without
  a cause).

## Queries

- `marks_expect_price`: the list price to expect of **one run**, not of a piece with all its runs. It is the 9th of 10
  known prices (rounded up) of the runs of this job, class and model; with fewer than 10 of them the highest run of the
  job, over all classes and models; else 0 (`SCOREBOOK_FROM_NOTHING`). All runs that are still known count, also those of
  gone pieces, each with its last `seat.cost`. A price of 0 is not known.
- `marks_look`, `marks_compare`, `marks_sum`: read-only views over `scorebook`. `marks_compare` returns `TOO_FEW`,
  `NO_DIFFERENCE_SEEN`, `BETTER`, or `WORSE` without changing any role. They see only the 64 pieces that stand in a cell.
- `marks_role_of`, `marks_choose`, `marks_find_exam`, `marks_find_run`, `marks_parse_exam`, `marks_owns_factory`.

## Limits

| Table | Limit | When exceeded |
|---|---|---|
| scorebook cells | 64 | counted in `dropped_cells` |
| model names | 64 | `CREW_FULL` on `crew.asked` 17; counted in `dropped_models` on other events |
| exams | 64 | `CREW_FULL` on `crew.asked` 19; counted in `dropped_exams` on fold |
| roles | 64 | `CREW_FULL` on `crew.asked` 17; counted in `dropped_roles` on fold |
| runs | 4,096 | a detached run goes first, then the oldest run (see above) |
| pieces per cell | 64 | the oldest piece in the cell leaves (from `scorebook`) |
| landings of gone pieces per cell | 30 | the 30 earliest are kept |
| factory owners | 8 | set in initial state |

## What it does NOT do

- No marks for people, no learned choice, no automatic role changes, no running of exams, no account or purse choices.
- Does not change any catalog or `.lock` file.

## Tests

| Test | Covers |
|---|---|
| `marks_judge_test` | `landed_then_taken_back`, also after 4,196 other seats, 14-day edges, which end gives a piece up, passed is not accepted, cost replacement without double tries, the price of one run when a piece has several, 9 and 10 known prices, compare query |
| `marks_reader_test` | `a_finding_counts_only_when_it_led_to_a_change`, `CREW_MISSED` and its limit, late words about a gone reading, invalid judge/result/findings combinations |
| `marks_exam_test` | `an_exam_row_becomes_one_event`, duplicate suppression, broken rows with exact offset, field and code, owner/caller/seal checks |
| `marks_r10_test` | `r10_an_exam_or_a_persons_word`, `not_examined` flag everywhere shown, exam matching, direct fold check |
| `marks_trial_test` | `the_first_day_has_no_figures`, `one_in_ten_until_thirty`, busy models, gone pieces (landed, failed, still open), `CREW_HARD` never trials, both rung orders |
| `marks_limits_test` | every table at its limit and limit + 1, late costs and words about a gone piece, unknown timestamps, full journal refold |
| `marks_fuzz` | random events, full cells, raw bytes and a whole exam row with changed bytes or cut short through `crew.asked` 19: a broken one is refused with its place, a good one is kept and gives no second event; invariants and full journal refold |
