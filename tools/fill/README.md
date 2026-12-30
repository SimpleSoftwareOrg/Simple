# tools/fill: how full the fixed tables of the club are

A table of the club has a fixed number of places. When the last one is taken, a new row is refused, and nobody hears of it. This program
reads an event file and says how full each table is that can refuse something:

    clubd fill --dir D

It is a word of the club's own program (`apps/club/clubd/clubd_words.c`), so that the sizes are always those of the release that is asked.
`D` holds `events.raw`: a copy, never the directory of a running server. The program folds the file as `clubd status` does (nothing is
written, no network) and prints one line for each table and one with the totals. No contents, only numbers.

```
fill 20% used=100 of=512 venue venue.calendar events
OVER 91% used=22 of=24 front endpoints.table menu.families
lost 3 posting posting.content posts_dropped
tables total=148 over=1
```

- `OVER`: 80 % or more is used (`FILL_OVER_PERCENT`).
- `lost`: how often a table let something go for want of room, counted since the first event. The number never falls, so it is no alarm by
  itself: whoever runs the program every day compares it with the day before.
- Exit code: 0 nothing is over, 3 at least one table is, 1 the file cannot be read or is newer than the program, 2 usage.
- The fullest first: `clubd fill --dir D | grep % | sort -k2 -rn`.

## The tables

`src/fill_<system>.c` lists them. A place is used when one byte of it is not zero; a text store and other counted tables are read from their
counter. The size of the state is compared, so a list that no longer fits the club stops the program and the test.

**Whoever adds a table that can refuse a row adds a line there.** The list was made from the code: every comparison of a counter with the size
of its table, and every answer that says "full", in the systems of the club (30 December 2026). Not listed, with the reason:

- Rings: the oldest row goes when they are full (the audits, sold nights, receipts, lines of invoices, checked links). Where such a table can
  still lose something, its counter is listed as `lost`.
- Mail and replies, and the changes of the menu: a finished row makes room for a new one. They refuse only when no row is finished.
- Queues of work under way (calls to other services, notices to be raised again): they empty by themselves.
- Tries of a screen: the 33rd takes the place of the oldest. The places of texts count them, the 32 for tries included.
- Copies that a system keeps of the table of another, with the same number of places: the original is listed.
- Limits of one row (grants of one case, members of one match, shifts of one night) and of one request.

`d1.seen contents` refuses nothing that anybody would see: when it is full, the texts, tickets and pictures of a further event are not
remembered as read, and are stored again at every pull. An event that is over keeps its row until it is removed.

The books of posting let events go that are over, and their counters of dropped events count those too. So neither the places nor the counters
are listed, only the events that are still to come (`events.coming`, for the book of the drafts, which has the same places and the same rule as
the others): when those fill the book, the next one stays out.

## Tests

`fill_test`: what counts as used, the percents, one line for each table over the invented club of `tools/dump/new`, a full table is named, a loss
is said and is no alarm, and the exit codes. `words_test` of `apps/club/clubd`: the words of the command, and that the folder
is the same afterwards.
