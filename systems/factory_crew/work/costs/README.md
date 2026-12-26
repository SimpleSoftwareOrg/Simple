# work.costs

What each run used in four separate numbers that are never added, and when a goal waits because it crossed 1.5 times its
price (#1254). A pure module: no I/O, no memory of its own, no price list of models, no chart, no minutes of people.
It is not linked into a program yet.

| Part | Content |
|---|---|
| handles | `crew.asked` 18 (price), `crew.seat_ended`, `crew.limit_seen`, `crew.purse_used` |
| folds | `crew.seat_given`, `crew.seat_ended`, `crew.seat_cost`, `crew.limit_seen`, `crew.purse_used`, `crew.goal_priced`, `crew.goal_over`, `crew.asked` 20 (bill) |
| emits | `crew.seat_cost`, `crew.goal_over`, `crew.goal_priced`, `crew.answered` |
| kept | 128 goals, the newest 256 runs, 64 persons with 31 days each, 64 windows, 64 talks, 64 bills, 64 bill requests, 512 seen answer keys |
| scratch | the same size as the book |

## Rule agents-R9

Tokens, list price, money paid and share of the week's limit stand side by side. No field holds a sum of two of them,
and no function in `costs.h` returns a mixed figure. An unknown amount in a query view is all ones (`UINT64_MAX` or
`UINT32_MAX`) and its bit in `known` is clear, never 0.

## Inputs and replacements

- `crew.seat_ended` in `work/catalog` carries one `tokens` field and no `list_price` or five-kind token split. The
  module keeps that total separately in `ended_total` and leaves the five-kind token bit and price bit clear until a
  `crew.seat_cost` row provides them.
- On the first `crew.seat_ended` of a run, the module emits one `crew.seat_cost` with whatever fields are already known;
  a doubled one writes nothing. When the week's meter moves later, a second `crew.seat_cost` for the same run has
  `share_ppm` set. An amount of money that comes after the end and changes the figure writes one more row; before the
  end it writes none.
- Folding a later `crew.seat_cost` replaces the run's figures instead of adding them. The goal's `used_ppm`, the
  person-day row and the talk row adjust by the difference with 128-bit (`low`/`high`) totals so a replaced value
  replaces its contribution without losing precision after crossing `UINT64_MAX`. While a total exceeds `UINT64_MAX`
  (or overflows 128 bits), query views return all ones and clear its `known` bit (or `ended_tokens_known` for
  `ended_total`).

## Limit shares (`lib/ds/sharesplit`)

- One `sharesplit_book` per `(account, window, limit_group)`, up to 64 windows. A 65th window is not stored and counts
  in `dropped_windows`.
- **One weekly limit gives the share of a run**, else two weekly limits would overwrite each other. For a run of
  Antigravity it is the group of its model: 1 when the name behind `crew.seat_given` begins with `gemini`, else 2, and
  the run counts in no other group. For any other program it is group 0, the whole account. All other limits keep only
  their own book and `not_explained_ppm`.
- While the meter stands still, the first sample and all ended runs wait until it moves.
- **While runs of the account still work and none has ended since, a rise waits too** and goes to the runs that end
  next. Only a rise that finds neither a working nor an ended run is `not explained` at once.
- What stays inexact: with several runs at once, a rise goes to those that ended in that time, by list price. Runs that
  still work get nothing of it. A rise that waits when the window begins again becomes `not explained`.
- **A new window**: the meter fell by one point or more, or the stated reset is one hour or more later. Then the rise is
  the whole sample. Smaller moves of the reset are the same window and do not add up; one that is an hour or more
  earlier is not taken. After a fall without a stated reset, the next stated one is only noted.
- A sample without `CREW_LIMIT_KNOWN_USED` is ignored. A sample above 400% is refused, counts in `refused_splits` and
  changes nothing else.
- A run without a known list price keeps its price bit clear (all ones in queries). `sharesplit` counts it in
  `runs_without_price`, its share stays unknown, and a rise that only such runs could explain is `not explained`.
- A list price above 10^12 (a million dollars) counts as not known here. When the prices of the waiting runs are more
  than that together, the first ones that fit are split and the rest waits, as after 64 runs.

## Goal prices and waiting

- `crew.asked` 18 (`CREW_ASK_PRICE`) sets `price_ppm` in points of a week's limit for a goal. Both a person and a
  program may set it before the goal is over.
- At 1.5 times the price (`2 * used_ppm >= 3 * price_ppm`), `crew.goal_over` is emitted once and `costs_goal_waits`
  returns true. Further rises do not emit `crew.goal_over` again.
- While a goal waits, a program cannot change its price (`CREW_NOT_AGREED`). A person may raise the price above the
  threshold or set `price_ppm` to 0 to lift the wait. Running seats end normally.
- A number seen with `CREW_JOB_ANSWERER` is a talk and refuses a price (`CREW_BAD_VALUE`), as long as the talk is one of
  the 64 kept ones or has a run among the newest 256. An older talk is not known any more and would get a price. Talks
  are tracked by `(person, day)` and by `talk`.
- **A full table of goals**: a new goal takes the place of the one that is unused for the longest time, has no price
  (never got one, or ended with 0) and no working run. When it comes back it begins at 0. The oldest talk gives way to a new one
  in the same way. Late figures of a run from before do not count in the new row.

## Money and bills

- A `crew.purse_used` row with `basis` 3 (bill) must have `run` 0; other bases must have `run` not 0;
  `CREW_ANSWER_WHOLE_RUN` must have `basis` 2. Invalid rows are ignored and count in `bad_amounts`.
- Duplicate `(purse, run, answer)` keys are ignored.
- When `CREW_ANSWER_WHOLE_RUN` arrives for a run, its amount replaces single-answer rows whether it came before or
  after them.
- Adding single-answer amounts past `INT64_MAX` marks money unknown, counts in `bad_amounts`, and emits a replacement
  `crew.seat_cost` with the money bit clear.
- A bill counts in the UTC month of `until_us` from the `crew.asked` 20 row named by `answer`. If that request is
  missing or has `until_us <= 0`, the bill is stored under month 0 (unknown). A total past `INT64_MAX` is unknown.

## Limits

| Table | Limit | When exceeded |
|---|---|---|
| goals | 128 | oldest goal without a price and a working run is replaced; when there is none, `CREW_FULL` on a price request and `dropped_goals` on a new run |
| runs | 256 | oldest run is replaced |
| persons | 64 | counted in `dropped_persons` |
| days per person | 31 | oldest day is replaced |
| windows | 64 | counted in `dropped_windows` |
| talks | 64 | oldest talk is replaced |
| bills (purse and month) | 64 | oldest month is replaced, month 0 first; a new month that is not later than the oldest kept one counts in `dropped_bills` |
| bill requests | 64 | oldest bill request is replaced |
| seen answer keys | 512 | oldest seen key is replaced |
| pending batch per window | 64 | extra pending runs wait and count in `overflow_pending` |

## Tests

| Test | Covers |
|---|---|
| `costs_share_test` | replacement vs addition, unknown price named, separate windows, still meter, > 400% refusal (including initial baseline), pending 65 waits, duplicate `seat_ended` |
| `costs_meter_test` | what is a new window and what is not, the rise of a working run, the one weekly limit of a run for both vendors, list prices at 10^12 and above, alone and as a sum |
| `costs_r9_test` | reads embedded `costs.h`: no banned mixed-cost name, no single- or multi-line scalar function declaration mentioning two of `token`/`price`/`money`/`share`, and no struct field mentioning two of them |
| `costs_goal_test` | 149% vs 150%, also through the meter alone, emitted once, program refused while over, person lifts wait, price 0, running seat started before `goal.over` finishes after it, pricing already over |
| `costs_money_test` | whole-run replaces answers before/after, duplicate single and whole-run keys, bad combinations (including bill with `CREW_ANSWER_WHOLE_RUN`), bill month and largest total, no row before the end, overflow emits clear `seat_cost` |
| `costs_limits_test` | talks refused pricing, person-day and talk totals, totals exact up to 64 bits and unknown above, late cost skips evicted day, table limits at limit and limit + 1 |
| `costs_room_test` | which goal and which talk leaves a full table, who stays, what a goal or talk that comes back counts, how long a talk refuses a price |
| `costs_fuzz` | random steps over all handled and folded events (`asked` 18/20, `seat_given`, `seat_ended`, `seat_cost`, `limit_seen`, `purse_used` single/whole-run/bill, `goal_priced`, `goal_over`) with invariants and full journal refold |

The tests use invented prices. The split was also tried once on about 5,000 real runs with their list prices and about
5,000 real meter samples: no sample was refused, and for each weekly limit the shares and `not explained` together were
exactly the rise of the meter.
