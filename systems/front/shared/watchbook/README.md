# notify.watchbook: the alarms about the program that are open

A module that only folds: `notify.watch_began` opens a row, `notify.watch_over` moves it to the past. The selector `notify.watch` is 6,160 bytes: 32
open alarms in the order they began, the 32 that ended last (the newest first), and `unapplied`, a count of events that said nothing new: a second
beginning, an end without a beginning, a full book, a broken event. A row holds the rule, the table for the rule "room", the value and the limit
that decided, the first 12 hexadecimal digits of the program that ran, and the two times.

Who decides is the application that watches itself; the measurements themselves are never in the event file (`docs/measurements.md`, R1 and R2).
This is not the list of notifications (`alerts`): there a subject is raised once for ever and a person ends it, here an alarm ends when its figure
is well again. An alarm of growth can also end because that growth became the usual one: `watchbook_growth_usual` says so, for the rules
and for the words.

| File | Pins |
|---|---|
| `tests/watchbook_test.c` | once for each rule and table, the order, the full book, the past, broken events |
| `tests/watchbook_fuzz.c` | any sequence of events leaves the rows packed, each open one found by its rule and subject |
