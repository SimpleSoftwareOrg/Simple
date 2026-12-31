# work.limits

What is left in each account, and whether its pace fits the goal (#1252). A pure module: no I/O, no memory of its own, no
text of a notice, no choice of an account. The rule of the pace is `lib/ds/paceline`. It is not linked into a program yet.

| Part | Content |
|---|---|
| handles | `clock.tick`, `proc.output_stored`, `crew.seat_ended` with the verdict limit, `crew.asked` 12, `rt.started` |
| emits | `proc.start_wanted`, `proc.kill_wanted`, `crew.limit_seen`, `pace_changed`, `reset_held`, `answered`, `clock.wake` |
| book | 64 accounts with 4 limits each: newest written sample, refusal, pace and since when; resets not used yet; 31,784 bytes |
| scratch | the same size: the book as this step leaves it |

## The table

- **Every 10 minutes** it asks for one run of the program `crew-usage` in the folder `usage`, without arguments, for at most
  5 minutes. That row of the process driver does not exist yet (`tools/lake/usage/command` was removed on 31 December 2026, last in 63113b7d2). **What it must do:** when it succeeds, print the lines of `windows.tsv` at once and then `end`, a tab and their number. Else print nothing.
- The account in the first column is **the number of the account** in the crew. Another label is left out.
- The table must be whole: 10 columns in each line, in order, no pair of account and window twice, the right number at the end, in the
  first piece of output. **Else nothing of it is used**: the run gets `proc.kill_wanted`, and `lost_tables` counts it. A run
  that brings no table is counted with the next request.
- Names of limits stand in `src/limits_name.c`, their numbers in `../catalog/README.md`. A name without a number is not written,
  and `limits_pace` says "not known" for a limit without a row.

| Vendor | Names |
|---|---|
| Anthropic | `five_hour`, `seven_day`, `seven_day_overage_included` |
| Google | `gemini-5h`, `gemini-weekly`, `3p-5h`, `3p-weekly` |

## When a sample is written

- The share moved by 1 point or more since the last written one, the state changed, or the reset moved by a minute or more,
  came or went. A vendor's reset may shake by seconds.
- **Or the written sample is 38 minutes old** and there is a newer one. So it stays below one hour also when one table is lost,
  and `paceline` finds no gap in the samples.
- An older sample than the written one changes nothing, nor does one from the future.
- One table writes at most 64 samples, those that are about to be too old first. The rest comes with the next table.

## The pace

- `pace_changed` is written only when the pace differs from the one said last. `since_us` is when the forecast left the goal,
  or now. The pace is looked at with each table and each request, so an event can be 10 minutes late; `limits_pace` is exact.
- **A sample older than 60 minutes, a stale one, one without a pace or a reset: not known.** Never "fits".
- An empty limit counts as 100% with no pace. When the goal is lower, it was used too fast.
- When the owner said `stop`, "too slow" is not said.

## Refusals

A run that ended with a limit is a sample "empty" with the source refusal. It says no window, so it goes to the limit whose
reset is nearest to the one of the refusal and less than an hour away. Resets within a minute of the nearest count as the same:
there the fullest limit is meant. Else it goes to the fullest one of the length that fits (6 hours, 8 days, longer); without a
reset to the fullest of all. **A limit that is empty now is the fullest**, so the refusals of many runs close one limit, and one
without a reset keeps the end that an earlier one gave. **A known reset that is still ahead and an hour or more away from the one
of the refusal means another limit.** So the choice goes in this order:

1. an empty limit with this end, or without a known one;
2. a limit with this reset, or without a known one, by its share; also an empty one when a newer table gives it this reset;
3. an open limit with another reset, by its share: the run was refused, and the table may be old;
4. when all are empty with other ends, the one whose end is the nearest before the reset gets the new end. When all end
   later, nothing is written: a refusal that fits no limit never says that work can go on earlier.

Without any row it becomes a limit of the whole account, but not for a vendor that has none: there it is left out.
`limits_refusal` keeps it until its reset, also when a later sample shows less (agents-R14).

## Resets not used yet

The owner of the account notes them. **The same `reset_held` once more is the reminder**: each time the account gets empty, and
48 hours before the last day. The same note twice writes nothing, so a repeat is always a reminder. 0 in `until_us`: end not known.

## Tests

`limits_write_test`: what is written. `limits_pace_test`: the pace and what is not known. `limits_table_test`: broken tables, the
request. `limits_refusal_test`, `limits_held_test`. `limits_week_test`: 1,008 tables for 6 accounts. `limits_fuzz`: tables, bytes,
refusals, notes, changes and times in any order; after each step no old sample has a pace, and the log folds to the same book.
