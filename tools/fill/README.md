# tools/fill: how full the fixed tables of the club are

A table of the club has a fixed number of places. When the last one is taken, a new row is refused, and nobody hears of it. This program
reads an event file and says how full each table is that can refuse something:

    fill_club --dir D

`D` holds `events.raw`: a copy, never the directory of a running server. The program folds the file as `clubd status` does (nothing is
written, no network) and prints one line for each table and one with the totals. No contents, only numbers.

```
fill 20% used=100 of=512 venue venue.calendar events
OVER 91% used=22 of=24 front endpoints.table menu.families
OVER 100% lost=3 of=0 posting posting.content posts_dropped
tables total=81 over=2
```

- `OVER`: 80 % or more is used (`FILL_OVER_PERCENT`), or something was lost.
- Exit code: 0 nothing is over, 3 at least one table is, 1 the file cannot be read or is newer than the program, 2 usage.
- The fullest first: `fill_club --dir D | sort -k2 -rn`.

## The tables

`src/fill_<system>.c` lists them. A place is used when one byte of it is not zero; a text store and the size of the tool list are read from
their counter. The size of the state is compared, so a list that no longer fits the club stops the program and the test.

**Whoever adds a table that can refuse a row adds a line there.** Tables that let the oldest row go when they are full (the rings of
the audits, sold nights, receipts, mail, posts) are not listed: they are full on purpose. Where such a table can still lose something, its
counter of losses is listed (`FILL_LOST`), as for the posts and publications of posting and for the sold nights.

`d1.seen contents` refuses nothing that anybody would see: when it is full, the texts, tickets and pictures of a further event are not
remembered as read, and are stored again at every pull. An event that is over keeps its row until it is removed.

The books of posting let events go that are over, and their counters of dropped events count those too. So neither the places nor the counters
are listed, only the events that are still to come (`events.coming`, for the book of the drafts, which has the same places and the same rule as
the others): when those fill the book, the next one stays out.

## Tests

`fill_test`: what counts as used, the percents, one line for each table over the invented club of `tools/dump/new`, a full table is named, and
the exit codes.
