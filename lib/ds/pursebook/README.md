# lib/ds/pursebook

Purses for keys and services that cost money, and how much may still be spent. Without a word of a person nothing may.
Pure, no clock. The caller owns the state (15,640 bytes); all zero is an empty book. The state is a fold over calls: the
same calls give the same bytes again, and a call that is refused or repeated changes no byte.

| Call | What it does | Refused when |
|---|---|---|
| `pursebook_name` | enters a purse, with or without a parent. Its limit is 0 | number 0, known, parent unknown or with a parent of its own, 32 purses |
| `pursebook_limit` | a person sets limit and period | no person, unknown purse or period, a limit above `INT64_MAX`, a time outside 2000 to 2099 |
| `pursebook_reserve` | keeps the most that a run may cost, before it starts | run or amount 0, run known, purse unknown or closed, no room here or in the parent, 64 live runs |
| `pursebook_use` | counts one answer of a run, or the whole run (`PURSEBOOK_WHOLE_RUN`) | run unknown, answer 0, answers missing |
| `pursebook_note` | counts a bill, which has no run | number 0, purse unknown, number too old |
| `pursebook_release` | ends a run and gives back what it did not use | unknown, ended already |
| `pursebook_look` | limit, used, reserved, state and room at a time; changes nothing | |

## Rules

- **Silence is 0** (rule agents-R4). Only `pursebook_limit` with a person changes a limit. That the number really stands
  for a person who agreed is the caller's word.
- **Amounts** are millionths of a currency unit. The book knows no currency: a parent and its children use the same one. A
  sum that reaches `UINT64_MAX` stays there until the next month, for `once` for ever.
- **Reserved** is, for each live run, what was reserved less the amount that counts for it so far.
- **Used + reserved** is above the limit only while the purse is closed. `room` is what a run can reserve now, `own_room`
  the same without the parent.
- **A run above its reservation** is counted fully and closes its purse (`PURSEBOOK_ABOVE_RESERVATION`). Neither a release,
  a lower amount nor a new month opens it, only a new word of a person: a limit that is not lower than the one before and
  is above what is used. So an owner who only lowers a limit opens nothing. The answers of its other runs still count.
- **`PURSEBOOK_APPLIED_AND_CLOSED`** says that the purse of this call was open before and is not now, that the run went
  above its reservation, or that a new limit left the purse shut.
- **A limit below what is used and reserved** closes too (`PURSEBOOK_ABOVE_LIMIT`), until it fits again.
- **Month.** It begins on the first day at 00:00 UTC. Used starts at 0 again, a reservation goes along. An older time counts
  in the month that runs, and a time outside 2000 to 2099 turns nothing.
- **Once.** No month takes anything from used. A higher limit gives only the difference. When a person changes `once` to `month`, the
  purse fills with the next month.
- **Parent.** One level, set when the purse is named. Each reservation and use counts in both. The parent closes like
  any purse, and then no child can reserve. Such a child says `PURSEBOOK_PARENT_CLOSED` and opens again with the
  parent. When several reasons hold, `look` names the first of: above the reservation, above the limit, parent closed.
- **The whole run.** Some vendors tell the cost of a whole run. That amount counts in place of all single answers of the
  run, whichever came first; an answer after it is `PURSEBOOK_REPEATED`. So a sum can fall, and a purse that was only above
  its limit opens again, with those below it.
- **Over the end of a month** an answer counts in the month of its call. The whole run counts in the month of its call with
  what the earlier months have not counted yet, never with less than 0. For `once` it counts fully. A purse that was changed
  from `month` to `once` counts of it only what the months before that word have not counted.
- **A bill** counts at most once for each purse and number. `until_us` is the end of the time it is for. When its last
  microsecond lies in an earlier month, a purse for each month does not count it now; any other bill, also with 0, counts in
  the month that runs. A purse `once`, or without a word yet, counts every bill. The book keeps the 64 highest numbers; one that is not above
  the highest number that had to go is refused (`PURSEBOOK_BILL_TOO_OLD`), so nothing counts twice.
- **Answers** of a run have the numbers 1, 2, 3 and so on, given by the caller. They may come in any order. One that is 64
  or more after the first missing one is refused (`PURSEBOOK_ANSWERS_MISSING`): hand in the missing ones, then it again.
- **A job without a figure.** A run that ends with `had_job` before any amount came counts with all that was reserved, in the
  month of its end. An amount that comes while that month runs, for `once` at any time, takes its place. Later the month
  keeps what it counted: an answer still counts fully in its own month, and the whole run only with what is above all that
  the earlier months counted, the reserved amount too. The reserved amount itself never causes an overrun.
- **After the end.** An amount that comes after `pursebook_release` is still counted. It closes the purse when the run is then
  above what was reserved for it, or the purse above its limit. The book keeps at least the last 64 ended runs for that.
  Later the run is unknown, so a run number is never used twice.
- A purse never leaves the book. Prices, keys, currencies and notices: not here.

## Tests

| Test | Covers |
|---|---|
| `pursebook_limit_test` | silence, who sets a limit, lower and higher limits, which limit ends an overrun, 32 purses |
| `pursebook_reserve_test` | the same money twice, missing values, 64 live runs, which run goes |
| `pursebook_answer_test` | repeats, order, uses above the reservation, late answers |
| `pursebook_whole_test` | whole runs in both orders, sums that fall, runs over the end of a month, jobs without a figure |
| `pursebook_bill_test` | bills once, for an earlier month, for a time that is not over; the 64 numbers |
| `pursebook_parent_test` | a common limit over several purses, and what those below say |
| `pursebook_month_test` | the second before and after a month ends, leap year, older and impossible times |
| `pursebook_fuzz` | any calls against a count that keeps every amount and adds up anew; the applied calls alone give the same bytes again |
