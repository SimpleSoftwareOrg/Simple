# outside.status

The system-scope selector of Outside that holds what the status of the outside systems is made of: for each connector
(iCash, the website database `d1`, Viva) and for the key fetch of Front, the open call, the last success, the last
failure, the outcome of that failure and the count of skipped records, and for iCash the receipts voided as gone (`plan/wave5/port.md` sections 2.1 and 2.2 row 27,
4.5 and 4.7, decisions D20, D39, D14, ruling F and the T671c row of section 11.5; rulings T1, AE1, AE2). It is fold-only:
no handler, no read, no slot, no scratch. It replaces the `status()` of the four old adapters (`icash_status`,
`d1sync_status`, `viva_status`, `keysync_status`), which `synctool` read. `sync_ask` (T675a) and `sync_view` (T675b) read
it; the waiting and failed change counts of the old status line come from `outside.venue` and `outside.money`, not from
here.

| Part | Content |
|---|---|
| module name | `outside.status`; descriptor `outside_status_module`; C prefix `outside_status` (D50) |
| selector | `outside.status` (`outside_status_status`, 192 bytes), the one member of `outside_status_state`: four `outside_status_adapter` of 40 bytes, in the old registry order `ICASH` 0, `ACCESS` 1, `D1` 2, `VIVA` 3, then `gone` (`outside_status_gone`, 16 bytes: `last_s`, `count`) and `list` (`outside_status_list`, 16 bytes) |
| folds | the 8 entries below, in this order, each external in its catalog |
| reads | none |

| Entry | Kind | Effect |
|---|---|---|
| `rt.started` | `EV_KIND_STARTED` | every adapter is emptied except an open call and its start time (D14); `gone` is kept |
| `icash.started`, `d1.started`, `viva.started` | `ICASH_STARTED`, `D1_STARTED`, `VIVA_STARTED` | the call opens: `call` and `started_s` (the head time in whole seconds) |
| `icash.ended`, `d1.ended`, `viva.ended` | `ICASH_ENDED`, `D1_ENDED`, `VIVA_ENDED` | for the open call only: it closes, and the record is judged (below) |
| `signin.fetch_status` | `SYNC_SIGNIN_FETCH_STATUS` | phase 1 opens the fetch, phase 2 closes the open fetch and is judged: outcome 0 is a success, any other a failure; any other phase changes nothing |

**Live iCash pulls only (F514b).** An `icash.started` or `icash.ended` whose `operation` is not a live one, 1 (`ITEMS`) to
10 (`GROUP_UPDATE`), changes nothing: it neither opens, replaces nor closes the open call, and is not judged. The backfill
(F515) re-pulls past receipts with an operation above 10, and the status must say how the live pulls fare: a backfill
success must never hide a failing live pull, and a backfill call must never take the open live call's place. Records
written so far all carry 1 to 10, so the status of every existing log is unchanged.

An `ended` for a call that is not the open one (or when no call is open, or its number is 0) changes nothing, as the old
`vivasync` and `keysync` folds ignored it. A new `started` replaces the open call. The time of a success or a failure is
the head time of the `ended` in whole seconds (`time_us / 1,000,000`); when that time is unknown (`INT64_MIN`) it is the
start time of the call, as the old folds took `started_utc`; an unknown start time is 0, which the view prints as
"never" (old: time 0 is never). No record holds a time: the head carries it (4.7).

## Receipts voided as gone from iCash

`icash.sync` puts a void for an open receipt that iCash no longer knows (its README, "Receipts gone from iCash") and,
once Money holds it as `VOID` (the void was accepted), ends a later `RECEIPT` call for it `OK` with `done.status` `VOID`
and `done.skipped` above 0, a pair no other answer has (a receipt read as
void has `skipped` 0). An `icash.ended` of the open iCash call with operation `RECEIPT`, outcome `OK` and that pair adds
one to `gone.count` (saturating) and sets `gone.last_s` to its time (the head time in whole seconds, or the start time of
the call when unknown); it is then judged as any other `ended`, so its `skipped` is still counted. `gone` survives
`rt.started`, unlike the adapters, so the count is that of the whole log.

A receipt whose void Money refused every time is given up by `icash.sync`: its call ends `OK` with `done.status` `OPEN`,
`done.skipped` above 0 and the flag `ICASH_DONE_NO_SUCH`, which no other answer has together. That adds one to
`gone.refused` (saturating, kept over `rt.started`), shown as "void refused".

## Incomplete listings

`list.cut` says for products, categories, completed, deleted and open receipts that the last listing iCash answered was
incomplete: it reached its limit (8 pages of 100 products, 2 of categories, 20 of completed and 10 of deleted or open
receipts, `ICASH_LIST_*`) without an end. For products and categories it also says that the rows read do not add up to the
total of the answer (`icash_list_whole`). The fold takes the offset from `icash.started` and the rows from `icash.ended`. A complete listing
clears it; `rt.started` keeps it. `sync.status` prints "the product list is incomplete", "the category list is
incomplete" or "the list of completed receipts is incomplete" (or deleted, open). `clubd status` does not: the deploy path accepts only its exact form.

## What an `ended` is judged as

Each judgement gives "success" (sets `last_ok_s`, adds the record's skipped count, saturating), "failure" (sets
`last_failure_s` and `last_outcome`), both, or neither. The rules are those of the old `apply_end` of each sync module,
reading the record only; where the old module decided from its own state, the choice is listed under "Choices".

| Record | Rule, first match wins |
|---|---|
| `icash.ended` | `note` NOT_CONFIGURED: failure NOT_CONFIGURED. `note` STALE, or `done.answer` LOGGED_IN, SESSION_LOST, SORT_REFUSED: neither. `done.answer` CHANGE_REFUSED: failure REFUSED. `outcome` OK: success with `done.skipped`. Else failure with `outcome` |
| `viva.ended` | `note` NOT_CONFIGURED: failure NOT_CONFIGURED. `note` ACCOUNT_OFF, or `done.answer` TOKEN: neither. `outcome` OK: success with `done.skipped`. Else failure with `outcome` |
| `d1.ended`, `outcome` OK, a read (operations 1 to 5 and 8, event content) | success; if `done` verdict is not `ROWS`, also failure BAD_ANSWER; else its `skipped` is added (not for `RESV_MISSING`, whose field is `dropped`) |
| `d1.ended`, `outcome` OK, `CHECK` | neither when the verdict is APPLIED, FAILED or NOT_APPLIED; else failure BAD_ANSWER |
| `d1.ended`, `outcome` OK, `PUSH` | neither when the verdict is APPLIED, FAILED or UNSURE; else failure BAD_ANSWER |
| `d1.ended`, `outcome` OK, any other operation | failure BAD_ANSWER |
| `d1.ended`, `outcome` REFUSED with `http_status` 0 (the request was never built) | a read: failure NOT_CONFIGURED; a push or check: neither |
| `d1.ended`, any other outcome | failure with that outcome; NOT_CONFIGURED for a push too |
| `signin.fetch_status` ended | `outcome` OK: success; else failure with `outcome`. Skipped keys are not counted (the old key fetch status never showed them) |

An `outcome` or a `note` above its range is a stored value (T1): it is kept as it is for a failure (the view prints "unknown
outcome N"), and matches no rule above, so an unknown `note` or `answer` falls through to `outcome`.

## Choices where the design is silent

- **`rt.started` empties the status** (`starts_empty_after_rt_started`) except an open call: the old sync states were not
  persistent, so "last successful pull" was "never" after a restart. The sync modules keep their open calls at a restart
  (D14) and the queue answers them in or after the same step, so this module keeps the call and its start time too and
  closes it when its `ended` comes. A converted log has no open call, so the state starts equal to its initial state (7.3).
- **No state of the sync module is read.** Three old decisions depended on it and cannot be taken here: a viva `SALES` call
  that ends `TOO_LARGE` while the window can still be halved is not a failure in the old code (here it is a failure TOO_LARGE);
  the `relogins` limit of iCash that turns a re-login into a failure UNAUTHORIZED (here the re-login answers change neither time);
  and the iCash receipt that is skipped after three failed fetches (counted in the old `skipped`, not here).
- **`skipped` accumulates** for iCash and Viva as the old count did. The old d1 count was the skipped records of the last
  completed pull of each of its five streams, summed; the status cannot see where a pull ends, so here it also accumulates
  the `skipped` of each page that holds rows. The view saturates it to 65,535 as the old status did.
- **The old status `in_flight`** is `call != 0`. The old iCash and Viva flag was "an operation is open", the old d1 flag
  "a call is open"; both are the open call here.

## Selectors

Both take `const outside_status_status *` and treat NULL as unavailable.

| Function | Old | Returns |
|---|---|---|
| `outside_status_adapter_of` | the `sync_slice` | the adapter at an index, NULL for an index past 3 |
| `outside_status_line_of` | `status()` | `last_ok_utc`, `last_failure_utc`, `last_outcome`, `in_flight`, `skipped_records` (saturated to 16 bits) of an adapter, and for `ICASH` `gone_count`, `gone_last_utc` and `void_refused` (0 for the others); false for NULL or an index past 3 |

## Files

| File | Content |
|---|---|
| `outside_status.h` | types, constants, selector functions, `outside_status_module` |
| `src/outside_status_glue.h`, `.c` | the fold thunks, the table, the descriptor |
| `src/outside_status_status.c` | the eight folds, each handing its record to the book |
| `src/outside_status_book.c` | open, close, restart, the gone count, the seconds of a head time |
| `src/outside_status_judge.c`, `_judge_d1.c` | what an `ended` is judged as; whether it is a receipt voided as gone |
| `src/outside_status_select.c` | the two selectors |
| `src/outside_status_part.h` | what the files of the module share |
| `tests/outside_status_bench.*`, `_bench_records.c` | the bench (a test kit): an Outside with the four subsystem catalogs and this module as a system-scope instance; record builders |
| `tests/outside_status_module_test.c` | the descriptor, the empty state, the selectors |
| `tests/outside_status_entry_test.c` | one test per status entry |
| `tests/outside_status_judge_test.c`, `_d1_test.c` | the rules above |
| `tests/outside_status_gone_test.c` | the gone count: a voided receipt counts with its time, an absent or read void receipt does not, a call not open does not, the count survives a restart, only the iCash line has it |
| `tests/outside_status_restart_test.c` | `starts_empty_after_rt_started` and the open call at a restart |
| `tests/outside_status_backfill_test.c` | iCash records of operations 0, 11, 12, 255 and 65,535 change nothing; a failing live pull stays visible through 80 backfill successes; 1 and 10 are live |
| `tests/outside_status_stored_test.c` | calls not open, call 0, unknown and extreme times, phases, saturation, extreme stored fields, refold |
| `tests/outside_status_model.*`, `outside_status_fuzz.c` | a model in standard C written from the old rules, and the fuzz target: up to 12 stored records with extreme fields (iCash operations 0 to 11 and 65,535) first, then compared with the model, then the lines, then a refold |
