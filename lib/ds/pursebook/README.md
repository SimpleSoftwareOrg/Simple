# lib/ds/pursebook

Purses for keys and services that cost money, and how much may still be spent. Without a word of a person nothing may.
Pure, no clock. The caller owns the state (7,696 bytes); all zero is an empty book. The state is a fold over calls: the
same calls give the same bytes again, and a call that is refused or repeated changes no byte.

| Call | What it does | Refused when |
|---|---|---|
| `pursebook_name` | enters a purse, with or without a parent. Its limit is 0 | number 0, known, parent unknown or with a parent of its own, 32 purses |
| `pursebook_limit` | a person sets limit and period and opens the purse | no person, unknown purse or period, a limit above `INT64_MAX`, a time outside 2000 to 2099 |
| `pursebook_reserve` | keeps the most that a run may cost, before it starts | run or amount 0, run known, purse unknown or closed, no room here or in the parent, 64 live runs |
| `pursebook_use` | counts one answer of a run | run unknown, answer 0, answers missing |
| `pursebook_release` | ends a run and gives back what it did not use | unknown, ended already |
| `pursebook_look` | limit, used, reserved, state and room at a time; changes nothing | |

## Rules

- **Silence is 0** (rule agents-R4). Only `pursebook_limit` with a person changes a limit. That the number really stands
  for a person who agreed is the caller's word.
- **Amounts** are millionths of a currency unit. The book knows no currency: a parent and its children use the same one.
- **Used + reserved** is above the limit only while the purse is closed. `room` is what a run can reserve now, `own_room`
  the same without the parent.
- **A use above its reservation** is counted fully and closes the purse of the run (`PURSEBOOK_APPLIED_AND_CLOSED`,
  `PURSEBOOK_ABOVE_RESERVATION`). Neither a release nor a new month opens it, only a new word of a person, also with the
  same limit. The answers of its other runs still count.
- **A limit below what is used and reserved** closes too (`PURSEBOOK_ABOVE_LIMIT`), until it fits again.
- **Month.** It begins on the first day at 00:00 UTC. Used starts at 0 again, a reservation goes along. An older time counts
  in the month that runs, and a time outside 2000 to 2099 turns nothing.
- **Once.** Used never goes back. A higher limit gives only the difference. When a person changes `once` to `month`, the
  purse fills with the next month.
- **Parent.** One level, set when the purse is named. Each reservation and use counts in both. The parent closes when it is
  above its own limit, and then no child can reserve.
- **Answers** of a run have the numbers 1, 2, 3 and so on, given by the caller. They may come in any order. One that is 64
  or more after the first missing one is refused (`PURSEBOOK_ANSWERS_MISSING`): hand in the missing ones, then it again.
- **After the end.** An answer that comes after `pursebook_release` is still counted, and as nothing is reserved for it, it
  closes the purse. The book keeps at least the last 64 ended runs for that. Later the run is unknown, so a run number is
  never used twice.
- A purse never leaves the book. Prices, keys, currencies and notices: not here.

## Tests

| Test | Covers |
|---|---|
| `pursebook_limit_test` | silence, who sets a limit, lower and higher limits, 32 purses |
| `pursebook_reserve_test` | the same money twice, missing values, 64 live runs, which run goes |
| `pursebook_answer_test` | repeats, order, uses above the reservation, late answers |
| `pursebook_parent_test` | a common limit over several purses |
| `pursebook_month_test` | the second before and after a month ends, leap year, older and impossible times |
| `pursebook_fuzz` | any calls against a plain count; the applied calls alone give the same bytes again |
