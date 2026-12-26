# lib/ds/attention

How many minutes and how many decisions did the factory cost a person? Pure, whole numbers only, no clock and no time zone:
with each sign the caller gives the number of the local day and the second at which that day ends. So days of 23 and 25 hours
are right. The caller keeps the `attention` (120 bytes, begins as zeros), one for each person.

## Signs: `attention_add`

| Sign | What it does |
|---|---|
| `ATTENTION_BEGIN` | opens a look at `entry` and ends the look before it. One look is open at a time, so two windows count once |
| `ATTENTION_END` | ends the look at `entry` |
| `ATTENTION_ANSWER` | the same, and it is one decision on its day, with or without a look |
| `ATTENTION_TIME` | says how late it is, so that days close. It is no sign of the person |

- **Five minutes** without a sign of the person end a look, and exactly these five minutes count. A later end or answer does
  not open it again.
- An end or answer for another entry does not end the open look, but its five minutes begin anew.
- A look over midnight is cut there: each day gets its own seconds, also when the next sign comes days later.
- The first look or answer is the first day of the person. Before it, `END` and `TIME` do nothing.
- `false` means refused, and nothing has changed: a time or day before the last call, a new day before the old one has ended,
  another end for the same day, a time that is not before the end of its day, an unknown kind. A caller whose clock went back
  gives the last time again.

`attention_on` gives seconds and decisions of today or of one of the 7 days before it, and zeros for any other day.

## The week: `attention_week`

It looks at the whole days before today, at most 7. A day without a look counts as 0; days before the first one do not count.

| Finding | When, with the start values of `attention_usual` |
|---|---|
| `ATTENTION_TOO_FEW_DAYS` | fewer than 3 whole days; then `is_queue` is false too |
| `ATTENTION_ABOVE_LIMIT` | the mean is above 85 minutes |
| `ATTENTION_ABOVE_TARGET` | the mean is above 60 minutes, but not above 85 |
| `ATTENTION_FITS` | otherwise |
| `is_queue` | more than 8 decisions on at least 5 of these days. It stands beside the minutes: both can hold |

The sum is compared with the figure times the days, not the rounded `mean_s`: one second too many in a week is seen.

At midnight give `TIME` of the new day first, then read `attention_on` of yesterday and `attention_week`.

It sees only what the caller gives it, compares nobody with anybody and stores nothing.

## Tests

`attention_look_test` and `attention_week_test` cover each rule at its edge. `attention_random_test` and `attention_fuzz` compare
days and findings with a second computation that paints each second of attention; the fuzz target also gives any numbers and
checks that a refused sign changes nothing.
