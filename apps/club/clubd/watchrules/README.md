# `watchrules`: when does an alarm about the program begin, and when is it over

A pure function, no module. `watchrules_next(book, figures, &change)` holds the figures of now against the open alarms of
`systems/front/shared/watchbook` and names the next change, or none. The caller sends it as `notify.watch_began` or `notify.watch_over`
(`watchrules_event`) and asks again when it is folded. So an alarm is told once when it begins and once when it is over, also over a restart.

| Rule | Begins | Over | Value at the end |
|---|---|---|---|
| slow | 3 of the last 50 requests were slow by our own fault, the last one within six hours | in six hours fewer than 1 of 50 requests | slow ones in six hours |
| turn | 3 long turns in this hour | none in six hours | turns in six hours |
| outside | over 180 s waited for other services in this hour | this hour and the three before each under 120 s | ms of the worst of the four hours |
| offline | the last start left the club away for over 15 s | the next one under 10 s, an exchange without a stop, or a day without a start | ms |
| growth | the event file grew by over 80 MB today | yesterday and the usual day were under 65 MB, and today is not over 80 | bytes of yesterday |
| room | a table is 80 % full | under 75 %, or there is no such table any more | percent, 0 without a table |
| failed | 5 failed requests in this hour, and over 1 %, without the looks that somebody left (one that waited 18 s was given up by the page and counts) | none in this hour and the three before | requests in four hours |

- An event holds the figure that decided and its limit, at the beginning and at the end.
- A figure that is not known (`known` false, or below 0) decides nothing: with it no alarm begins and none ends. A table that is listed
  without a percentage is such a figure. Before the tables are counted (`table_count` 0) no alarm about room changes, and before the sums
  are read back after a start (`sums_known`) none of the others.
- Between the two limits an alarm stays as it is, and every alarm stays open for at least six hours. So one source begins at most four times
  in 24 hours, and all together, with 32 places in the book, write at most 256 events in 24 hours (`WATCHRULES_EVENTS_A_DAY`).
- The time between two clocks counts without its sign, so a clock that is set back does not hold an alarm open for ever.
- A day is a day in UTC.
- Growth that lasts a week is the usual one. `grown_usual` is the middle one of the last six whole days, and it is known only when each of the
  six is. After seven days, when it is 65 MB or more, the alarm ends with it and with the new limit, 8/5 of it, as 80 MB is of the usual 50. One
  day alone decides nothing: a day of 600 MB after a week of 70 ends the old alarm and begins the next one.
- The limit comes down again by itself: it is never above 8/5 of the usual growth of the last week, and never below 80 MB. While that week is
  not known, 80 MB counts: better one alarm too many than a silent one.
- One quiet day does not end the alarm: the usual day must be under 65 MB too. So days of 90 and 40 MB in turn are not an alarm every other day.
  While the week is not known, the alarm stays.
- The limits stand beside what is usual. Measured from the rows of the request times, 13 hours of 30 December 2026, 5 to 18 UTC, a day without a
  night at the club; to be looked at again after a real evening:

  | Rule | Usual | Begins |
  |---|---|---|
  | slow | none over 1 s by our own fault, of 65 to 405 requests an hour | 3 of the last 50 |
  | turn | none over 500 ms, the longest of any hour 0 to 205 ms | 3 in an hour |
  | outside | 54 to 88 s in a whole hour, 273 ms a wait, 1.4 s the longest | 180 s, twice the busiest hour |
  | offline | 2 to 6 s, 28 stops | 15 s |
  | growth | 50 MB a day | 80 MB |
  | failed | none | 5 in an hour: five looks, presses or calls of people that a stall swallows; what open pages ask by themselves is not in it |

  The lines "slow turn" of the journal are no measure for a limit: at most one is written a minute, so they showed a third of the waits.
- slow and failed wait until two full days of figures are there.
- Tables take at most 26 places of the book, so each of the other six rules always has its own.

`tests/watchrules_test.c` has an ordinary day that tells nothing and one planted fault for each rule, every
figure unknown, and three days in which every figure turns from good to bad each minute. `tests/watchrules_fuzz.c`: for any
figures the changes come to an end, each is a valid event, and the book takes each.
