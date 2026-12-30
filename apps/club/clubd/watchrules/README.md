# `watchrules`: when does an alarm about the program begin, and when is it over

A pure function, no module. `watchrules_next(book, figures, &change)` holds the figures of now against the open alarms of `systems/front/shared/watchbook` and names the
next change, or none. The caller sends it as `notify.watch_began` or `notify.watch_over` (`watchrules_event`) and asks again when it is folded. So
an alarm is told once when it begins and once when it is over, also over a restart.

| Rule | Begins | Over | Value |
|---|---|---|---|
| slow | 3 of the last 50 requests were slow by our own fault | none of them, or 24 hours without | slow ones of 50 |
| turn | 3 long turns in this hour | none in six hours | turns |
| outside | over 60 s waited for other services in this hour | this hour and the three before each under 40 s | ms |
| offline | the last start left the club away for over 30 s | the next one under 25 s | ms |
| growth | the event file grew by over 80 MB today | yesterday was under 65 MB, and today is not over 80 | bytes |
| room | a table is 80 % full | under 75 %, or there is no such table any more | percent |
| failed | 5 failed requests in this hour, and over 5 % | none in this hour and the three before | requests |

- Between the two limits an alarm stays as it is.
- slow and failed wait until two full days of figures are there.
- Before the sums are read back after a start (`sums_known`), and before the tables are counted (`table_count` 0), nothing begins and nothing ends.
- A figure that is not known is `WATCHRULES_NOT_KNOWN`.
- A table stands once in the list; a figure that says both keeps the alarm.
- When the book is full, no further alarm begins until one is over.

`tests/watchrules_test.c` has an ordinary day that tells nothing and one planted fault for each rule. `tests/watchrules_fuzz.c`: for any
figures the changes come to an end, each is a valid event, and the book takes each.
