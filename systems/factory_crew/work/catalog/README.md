# crew.work catalog

The subsystem catalog of the part `work` of the system `crew` (scope 1, kinds from 4,096): what the factory knows about accounts, limits,
money, seats, costs and quality. These events are kept for ever: a field never changes, a range only grows, a new entry comes at
the end. The longest text cannot grow either, because the hash of an entry contains it.

`lib/rt/evcat` wants the name of the part in front of each entry, so a dot of the plan is an underscore here. In C everything begins with
`crew_`. All 25 entries are external and consumed: a book for the whole system may fold only such events. Another system sees
one only through a route.

| Index | Entry | In the plan | Bytes | Text behind it | Says |
|---|---|---|---|---|---|
| 0 | `work.crew_asked` | `crew.asked` | 56 | up to 512 | a person, or a program for a person, wants something changed |
| 1 | `work.crew_answered` | `crew.answered` | 24 | | what became of it |
| 2 | `work.account_added` | `account.added` | 40 | name, up to 104 | an account and whose it is |
| 3 | `work.account_changed` | `account.changed` | 32 | | goal, reserve, runs at once, word of the owner, closed |
| 4 | `work.account_lent` | `account.lent` | 48 | | a loan begins or ends |
| 5 | `work.account_bound` | `account.bound` | 32 | | a goal stays on this account |
| 6 | `work.vendor_rule` | `vendor.rule` | 56 | | what a vendor allows, as read on a day |
| 7 | `work.limit_seen` | `limit.seen` | 56 | | how much of a limit is used |
| 8 | `work.pace_changed` | `pace.changed` | 48 | | too fast, too slow, or it fits again |
| 9 | `work.reset_held` | `reset.held` | 32 | | resets a vendor granted that are not used yet |
| 10 | `work.purse_set` | `purse.set` | 56 | | a money limit |
| 11 | `work.purse_used` | `purse.used` | 40 | | money spent |
| 12 | `work.purse_shut` | `purse.shut` | 32 | | nothing more is spent from it |
| 13 | `work.role_set` | `role.set` | 24 | model, up to 64 | the model for a job, a class and a rung |
| 14 | `work.seat_asked` | `seat.asked` | 72 | | a step wants a run |
| 15 | `work.seat_given` | `seat.given` | 80 | model, up to 64 | the run gets account and model; **its number is the run** |
| 16 | `work.seat_waits` | `seat.waits` | 32 | | why not now, and when to look again |
| 17 | `work.seat_still` | `seat.still` | 40 | | after a restart: this step is not lost |
| 18 | `work.seat_ended` | `seat.ended` | 48 | | how the run ended and what that means for its item |
| 19 | `work.seat_cost` | `seat.cost` | 96 | | what the run used, in figures that are never added |
| 20 | `work.goal_priced` | `goal.priced` | 24 | | what a goal may cost |
| 21 | `work.goal_over` | `goal.over` | 16 | | it costs one and a half times that |
| 22 | `work.judged` | `work.judged` | 32 | | what a check, a reader or time said about the work of a run |
| 23 | `work.exam_done` | `exam.done` | 64 | model, up to 64 | a model did an exam |
| 24 | `work.brief_given` | `brief.given` | 64 | | which records a run got |
| 25 to 33 | `proc.*` | | | | all nine of `lib/mod/proc/catalog`: the usage command |
| 34 to 36 | `io.blob_part`, `io.blob_close`, `io.blob_stored` | | | | a stored order for a run |
| 37, 38 | `clock.tick`, `clock.wake` | | | | time |

## Fields

Each field with its place, type and range. "not 0" for a u64 is 1 to 2^63 - 1. Every other u64 begins at 0 and ends there too, except `answer_to`,
`tokens_left` and `records`, which take every value. An i64 begins at 0.

| Entry | Fields |
|---|---|
| `work.crew_asked` | 0 `answer_to` u64; 8 `person` u64, not 0; 16 `about` u64; 24 `second` u64; 32 `value` u64; 40 `until_us` i64; 48 `text_bytes` u16, 0 to 512; 50 `what` u8, 1 to 20; 51 `caller` u8, 1 to 2; 52 `text_seal` u8, 0 to 255; 53 `reserved` u8[3] |
| `work.crew_answered` | 0 `asked` u64, not 0; 8 `made` u64; 16 `result` u8, 1 to 9; 17 `reserved` u8[7] |
| `work.account_added` | 0 `account` u64, not 0; 8 `person` u64, not 0; 16 `login` u64; 24 `login_version` u32; 28 `goal_milli` u16, 0 to 1,000; 30 `reserve_milli` u16, 0 to 1,000; 32 `runs_at_once` u16, 1 to 64; 34 `name_bytes` u16, 1 to 104; 36 `vendor` u8, 1 to 32; 37 `basis` u8, 1 to 2; 38 `own_work` u8, 0 to 1; 39 `name_seal` u8, 0 to 255 |
| `work.account_changed` | 0 `account` u64, not 0; 8 `person` u64, not 0; 16 `until_us` i64; 24 `value` u32; 28 `what` u8, 1 to 5; 29 `reserved` u8[3] |
| `work.account_lent` | 0 `account` u64, not 0; 8 `owner` u64, not 0; 16 `person` u64; 24 `goal` u64; 32 `until_us` i64; 40 `state` u8, 1 to 3; 41 `reserved` u8[7] |
| `work.account_bound` | 0 `goal` u64; 8 `account` u64, not 0; 16 `person` u64, not 0; 24 `vendor` u8, 1 to 32; 25 `reserved` u8[7] |
| `work.vendor_rule` | 0 `read_us` i64; 8 `person` u64, not 0; 16 `page_digest` u8[32]; 48 `vendor` u8, 1 to 32; 49 `own_program_only` u8, 0 to 2; 50 `login_on_server` u8, 0 to 2; 51 `account_change` u8, 0 to 3; 52 `public_code` u8, 0 to 2; 53 `reserved` u8[3] |
| `work.limit_seen` | 0 `account` u64, not 0; 8 `read_us` i64; 16 `resets_us` i64; 24 `early_end_us` i64; 32 `late_end_us` i64; 40 `used_ppm` u32; 44 `pace_ppm_per_hour` u32; 48 `window` u8, 1 to 32; 49 `state` u8, 1 to 7; 50 `known` u8, 0 to 31; 51 `source` u8, 1 to 2; 52 `limit_group` u8, 0 to 32; 53 `reserved` u8[3] |
| `work.pace_changed` | 0 `account` u64, not 0; 8 `owner` u64, not 0; 16 `since_us` i64; 24 `resets_us` i64; 32 `forecast_ppm` u32; 36 `goal_ppm` u32; 40 `window` u8, 1 to 32; 41 `state` u8, 0 to 3; 42 `limit_group` u8, 0 to 32; 43 `reserved` u8[5] |
| `work.reset_held` | 0 `account` u64, not 0; 8 `person` u64, not 0; 16 `valid_until_us` i64; 24 `count` u8, 0 to 32; 25 `reserved` u8[7] |
| `work.purse_set` | 0 `purse` u64, not 0; 8 `above` u64; 16 `person` u64, not 0; 24 `login` u64; 32 `limit` u64; 40 `act` u64; 48 `period` u8, 1 to 2; 49 `kind` u8, 1 to 3; 50 `reserved` u8[6] |
| `work.purse_used` | 0 `purse` u64, not 0; 8 `run` u64; 16 `answer` u64, not 0; 24 `amount` u64; 32 `basis` u8, 1 to 3; 33 `reserved` u8[7] |
| `work.purse_shut` | 0 `purse` u64, not 0; 8 `used` u64; 16 `limit` u64; 24 `reason` u8, 1 to 3; 25 `reserved` u8[7] |
| `work.role_set` | 0 `person` u64, not 0; 8 `exam` u64; 16 `job` u8, 1 to 32; 17 `work_class` u8, 1 to 2; 18 `rung` u8, 0 to 7; 19 `program` u8, 1 to 32; 20 `effort` u8, 0 to 5; 21 `vendor` u8, 1 to 32; 22 `model_bytes` u16, 1 to 64 |
| `work.seat_asked` | 0 `step.seq` u64, not 0; 8 `step.cluster` u32, not 0; 12 `step.epoch` u32, not 0; 16 `item` u64, not 0; 24 `goal` u64, not 0; 32 `person` u64, not 0; 40 `run_before` u64; 48 `tokens_left` u64; 56 `minutes_left` u32; 60 `job` u8, 1 to 32; 61 `work_class` u8, 1 to 2; 62 `is_public` u8, 0 to 1; 63 `faults` u8, 0 to 32; 64 `level` u8, 1 to 4; 65 `worst_origin` u8, 1 to 4; 66 `own_work` u8, 0 to 1; 67 `place` u8, 0 to 16; 68 `marks` u8, 0 to 1; 69 `reserved` u8[3] |
| `work.seat_given` | 0 `asked` u64, not 0; 8 `item` u64, not 0; 16 `goal` u64, not 0; 24 `account` u64, not 0; 32 `person` u64, not 0; 40 `goes_on` u64; 48 `purse` u64; 56 `reserved_amount` u64; 64 `expected_ppm` u32; 68 `model_bytes` u16, 1 to 64; 70 `job` u8, 1 to 32; 71 `work_class` u8, 1 to 2; 72 `program` u8, 1 to 32; 73 `rung` u8, 0 to 7; 74 `effort` u8, 0 to 5; 75 `reason` u8, 1 to 6; 76 `own_work` u8, 0 to 1; 77 `reserved` u8[3] |
| `work.seat_waits` | 0 `asked` u64, not 0; 8 `account` u64; 16 `until_us` i64; 24 `reason` u8, 1 to 16; 25 `reserved` u8[7] |
| `work.seat_still` | 0 `step.seq` u64, not 0; 8 `step.cluster` u32, not 0; 12 `step.epoch` u32, not 0; 16 `asked` u64, not 0; 24 `until_us` i64; 32 `state` u8, 1 to 3; 33 `reserved` u8[7] |
| `work.seat_ended` | 0 `run` u64, not 0; 8 `asked` u64, not 0; 16 `account` u64, not 0; 24 `resets_us` i64; 32 `tokens` u64; 40 `seconds` u32; 44 `verdict` u8, 1 to 13; 45 `item_end` u8, 1 to 7; 46 `worst_origin` u8, 1 to 4; 47 `resting` u8, 0 to 1 |
| `work.seat_cost` | 0 `run` u64, not 0; 8 `item` u64, not 0; 16 `goal` u64, not 0; 24 `account` u64, not 0; 32 `fresh_tokens` u64; 40 `cache_read_tokens` u64; 48 `cache_write_short_tokens` u64; 56 `cache_write_long_tokens` u64; 64 `out_tokens` u64; 72 `list_price` u64; 80 `money_paid` u64; 88 `share_ppm` u32; 92 `known` u8, 0 to 15; 93 `reserved` u8[3] |
| `work.goal_priced` | 0 `goal` u64, not 0; 8 `person` u64, not 0; 16 `price_ppm` u32; 20 `reserved` u8[4] |
| `work.goal_over` | 0 `goal` u64, not 0; 8 `used_ppm` u32; 12 `price_ppm` u32 |
| `work.judged` | 0 `run` u64, not 0; 8 `item` u64, not 0; 16 `judging_run` u64; 24 `findings` u16; 26 `right` u16; 28 `judge` u8, 1 to 5; 29 `result` u8, 1 to 5; 30 `reserved` u8[2] |
| `work.exam_done` | 0 `exam_digest` u8[32]; 32 `tokens` u64; 40 `list_price` u64; 48 `seconds` u32; 52 `right` u16; 54 `asked` u16, not 0; 56 `job` u8, 1 to 32; 57 `program` u8, 1 to 32; 58 `effort` u8, 0 to 5; 59 `vendor` u8, 1 to 32; 60 `model_bytes` u16, 1 to 64; 62 `reserved` u8[2] |
| `work.brief_given` | 0 `run` u64, not 0; 8 `records` u64[6]; 56 `bytes` u16; 58 `group` u8, 1 to 2; 59 `count` u8, 0 to 6; 60 `reserved` u8[4] |

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated. `_us` counts like the time in the head: microseconds since
  1970. 0 in `until_us` is "no end" for a word or a loan, and "not known" where a time to look again is meant.
- **Not there** is 0 for a number of something: `about`, `made`, `run_before`, `goes_on`, `act`, `exam`, `above`, `login`. **Not known** is all ones for
  `forecast_ppm`, `expected_ppm`, `tokens_left` and `minutes_left` (there: no limit). Where an event has `known`, a figure without its bit is 0 and means nothing.
- `ppm` are parts per million of a limit window; for a goal, of the limit of one week. `milli` are thousandths. `limit`, `amount`, `used` of a purse,
  `reserved_amount`, `list_price` and `money_paid` are millionths of a unit of money; a list price is in US dollars.
- **Numbers.** `account` and `purse` are the number of the `crew_asked` that made them, `run` that of its `seat_given`, `asked` that of the `seat_asked`,
  or of the `crew_asked` in `crew_answered`. `item` and `goal` are the log numbers of their keys; the whole key of the step is in `step`. An item with no
  goal above it is its own goal. **An answer in a talk** (job 9) is no step of an item: `step.seq` is the number of `chat.answer_wanted`,
  `item` and `goal` are the number of the talk.
- `person`, `owner`: a person of the factory, from 1. `person` 0 in `account_lent` is everybody.
- **One limit of an account** is `account`, `window` and `limit_group` together, in `limit_seen` and in `pace_changed`. An account can have several limits
  of the same length, for example a weekly one for each group of models. `limit_group` tells them apart; 0 is the limit of the whole account. Its numbers
  belong to the vendor of the account. A limit whose name has no number yet is not written and counts as not known, until it gets the next free number
  in the table below. It never goes under the number of another one.
- **One amount of a purse** is `purse`, `run` and `answer` together: a second row with the same three is a repeat and changes nothing. `answer` is never 0.
  With a `run` it is the place of the answer among the answers of this run, from 1, in the order in which each first appears in the output of the run.
  An answer that is read again, also after a restart, keeps its place; it is written once, when it is whole. A run that goes on with an
  older session begins at 1 again and counts only its own answers. For one answer only one amount is written: the one the vendor told, when there is
  one, else the computed one. **A bill** (`basis` 3) has `run` 0, and `answer` is the number of the `crew_asked` that noted it,
  so the bills of two months are two amounts.
- **The whole run in one amount.** Some vendors tell the cost only for a whole run. Then `answer` is 2^63 - 1 (`CREW_ANSWER_WHOLE_RUN`): the whole run, as
  told by the vendor. It goes only with `basis` 2 and a `run`, and a run has at most one such row. A reader that finds it counts it **in place of all rows
  of the single answers of this run**, whichever came first. Without it, the reader counts the sum of the single answers.
- **A choice that will grow** has room up to 32: `job`, `vendor`, `program`, `window`, `limit_group`. A model is a name in the text and never a number.

### Rules that stand in the layouts

- **agents-R1.** `seat_given` cannot be written without item, goal, account and person. **Work of the factory itself has a person too**, with `own_work` 1:
  the one who opened its goal, or the first owner.
- **agents-R4.** `act` is the number of the act with which a person allowed the limit. A `purse_set` with `act` 0 never opens money. Every fold
  takes the limit from `crew_purse_limit` (`crew_purse.h`, target `:purse`), which is 0 then.
- **agents-R9.** Tokens, list price, money paid and share stand side by side in `seat_cost`. No field holds a sum of them. A later row for the same
  run takes the place of the earlier one.

### Names that a person types in

`docs/architecture.md` 9.5: personal data in a log is sealed for each person. An account is named by a person, so its name is held like the names in
`lib/mod/passkeys` and `lib/mod/keyring`. `name_seal` and `text_seal` say how: 0 is plain, for invented people and for texts without a person in them (a model,
a row of an exam); any other number is the version of the key of `person` that sealed the text. The edge seals, no module opens anything. A name has at
most 64 bytes, with room of 40 for the seal.

### What is asked for: `what` in `crew_asked`

`answer_to` is the number of the connection that waits, 0: nobody. `value` packs small choices as bytes, the first one lowest.

| `what` | `about` | `second` | `value` | Text |
|---|---|---|---|---|
| 1 a new account | login | its version | vendor, basis, own work | name |
| 2 goal, 3 reserve, 4 runs at once | account | | the new one, as in `account_added` | |
| 5 word | account | | 0 none, 1 run, 2 slow, 3 stop, 4 more; `until_us` its end | |
| 6 close | account | | | |
| 7 lend, 8 take back | account | person, 0 everybody | goal, 0 all; `until_us` the end | |
| 9 bind a goal, 10 bind my next goal | account | goal, 0 for 10 | | |
| 11 rule of a vendor | when the page was read, `_us` | | vendor, then the four answers in the order of the fields | digest of the page, 64 hexadecimal digits |
| 12 resets not used yet | account | | how many; `until_us` valid until | |
| 13 money limit for each month, 14 for once | login, 0: a service from outside | purse above | limit | |
| 15 a common limit for each month | | | limit | |
| 16 another limit | purse | | limit | |
| 17 role | exam | | job, class, rung, program, effort, vendor | model |
| 18 price | goal | | `price_ppm` | |
| 19 exam | | | | one row of the exam program |
| 20 bill of a service | purse | | amount | |

`result` in `crew_answered`: 1 done, 2 not yours, 3 not found, 4 full, 5 bad value, 6 the vendor forbids it, 7 the rule of the vendor is not known,
8 no person agreed, 9 withdrawn by a newer request. "Not yours" says nothing about whether the account exists.

### Numbers of the choices

| Field | Numbers |
|---|---|
| `vendor` | 1 Anthropic, 2 Google, 3 OpenCode |
| `program` | 1 Claude Code, 2 Antigravity, 3 OpenCode |
| `basis` of an account | 1 plan, 2 key |
| `caller` | 1 person, 2 program |
| `what` in `account_changed` | 1 goal, 2 reserve, 3 runs at once, 4 word, 5 closed |
| `state` in `account_lent` | 1 lent, 2 taken back, 3 its time is over |
| `own_program_only`, `login_on_server`, `public_code` | 0 not known, 1 yes, 2 no. Not known counts as the answer that forbids |
| `account_change` | 0 not known, 1 never, 2 by a person, 3 by itself |
| `window` | 1 some hours, 2 a week, 3 a month |
| `limit_group` | 0 the whole account. Anthropic: 1 `seven_day_overage_included`. Google: 1 the Gemini models, 2 the models of other makers |
| `state` in `limit_seen` | 1 empty, 2 stale, 3 no pace, 4 no reset, 5 lasts, 6 may empty, 7 empties: the states of `tools/lake/usage/window` in their order |
| `known` in `limit_seen` | bits: 1 used, 2 reset, 4 pace, 8 early end, 16 late end |
| `source` | 1 the usage command, 2 a refusal of the vendor |
| `state` in `pace_changed` | 0 not known, 1 fits, 2 too fast, 3 too slow |
| `period`, `kind` of a purse | 1 month, 2 once; 1 key, 2 service, 3 common: only others under it |
| `answer` | from 1; 2^63 - 1 the whole run, as told by the vendor |
| `basis` in `purse_used` | 1 computed from tokens, 2 told by the vendor, 3 a bill |
| `reason` in `purse_shut` | 1 limit reached, 2 more than was reserved, 3 the purse above is shut |
| `job` | 1 analyst, 2 designer, 3 critic, 4 coder, 5 reader, 6 investigator, 7 clerk, 8 lead, 9 answerer |
| `work_class`, `rung` | 1 plain, 2 hard; 0 the first rung |
| `effort` | 0 not set, 1 low, 2 medium, 3 high, 4 higher, 5 most |
| `level` | 1 now, 2 high, 3 usual, 4 later |
| `worst_origin` | 1 owner, 2 user, 3 the factory, 4 foreign. Not known is 4 |
| `marks` | bit 1: another model than the author's |
| `place` | which one of several readers, 0: the only one |
| `reason` in `seat_given` | 1 first in the table, 2 the rung after faults, 3 another vendor because the first is empty, 4 trial of a new model, 5 the account needs more work, 6 its session is warm |
| `reason` in `seat_waits` | 1 limit, 2 pace, 3 word of the owner, 4 account busy, 5 all seats taken, 6 no account, 7 needs a prepaid key, 8 purse, 9 price of the goal, 10 the item has no tokens or minutes left, 11 no model, 12 sign-in ended, 13 halted, 14 a person must say, 15 limit not known, 16 the list is full |
| `state` in `seat_still` | 1 waits, 2 runs, 3 rests |
| `verdict` | 1 done, 2 failed, 3 without what it must hand in, 4 question, 5 limit, 6 sign-in ended, 7 time over, 8 killed, 9 stopped for memory, 10 stopped for disk space, 11 dropped, 12 refused, 13 withdrawn |
| `item_end` | 1 done, 2 back, 3 up, 4 question, 5 fault of the work, 6 fault from outside, 7 limit. Only 5 counts as a try |
| `known` in `seat_cost` | bits: 1 tokens, 2 list price, 4 money paid, 8 share |
| `judge` | 1 checks, 2 reader, 3 landing, 4 release, 5 person |
| `result` in `judged` | 1 passed, 2 sent back, 3 landed, 4 taken back, 5 a reader missed a fault. Passed is not accepted |
| `group` | 1 gets records, 2 control group |

`goal_milli` is in thousandths and `goal_ppm` in parts per million, as the plan has them. The five kinds of tokens are new input, read from the cache, written to
the cache for a short and for a long time, and output with thinking. A run that got more than 6 records has a second `brief_given`; `count` says how many
places of `records` are used.

`lib/rt/evcat` checks ranges. It cannot check one field against another, so a reader refuses a word above 4, a sum over the limit of a purse, a
`count` that does not fit `records`, a bill with a `run`, any other amount without one, and an amount of a whole run with another `basis` than 2.

## Files

`work.lock` is the output of `python3 -I -B tools/evlock.py write systems/factory_crew/work/catalog`; `crew_work_lock_test` holds it to the catalog.
`crew_rows_test` compares every field with a table of the plan, `crew_codes_test` pins the numbers above, `crew_payload_test` tries the smallest and the largest record,
each spare byte and each choice at its edges, and the keys of limits and amounts, `crew_purse_test` folds a money limit, `crew_work_fuzz` changes records at random.
